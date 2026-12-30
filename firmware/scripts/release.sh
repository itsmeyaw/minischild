#!/bin/sh
# The steps of .github/workflows/release.yml, so that they also run on a Mac:
#   release.sh next               the version that the commits since the last one make
#   release.sh summary VERSION    what that version brings, as Markdown
#   release.sh onmain COMMIT      the commit is on origin/main
#   release.sh check TAG          the tag is vX.Y.Z and the public key is there
#   release.sh build TAG FOLDER   build the firmware of this tag, without the private key
#   release.sh size FIRMWARE      it fits an app slot
#   release.sh sign TAG FOLDER    write the manifest and sign it, with UPDATE_SIGNING_KEY
#   release.sh verify FOLDER      signature, manifest and firmware belong together
#   release.sh publish TAG FOLDER upload to a draft and publish it, with gh
# FOLDER is relative to firmware/. Sign needs only git and openssl, verify only openssl.
set -eu
cd "$(dirname "$0")/.."
public_key=update_public_key.pem

fail() {
  echo "release: $*" >&2
  exit 1
}

# Callers assign the result first: inside an argument a failure would go unnoticed.
sha256() {
  line=$(openssl dgst -sha256 -r "$1") || line=
  hash=${line%% *}
  case $hash in *[!0-9a-f]*) hash= ;; esac
  [ ${#hash} -eq 64 ] || fail "no SHA-256 of $1"
  echo "$hash"
}

size_of() {
  bytes=$(wc -c <"$1") || fail "cannot read $1"
  echo $((bytes))
}

# The highest vX.Y.Z tag that HEAD builds on, nothing before the first.
last_version() {
  tags=$(git tag --merged HEAD --list 'v*') || fail "cannot list the version tags"
  printf '%s\n' "$tags" | grep -xE 'v[0-9]+\.[0-9]+\.[0-9]+' | sort -V | tail -n 1
}

# Conventional Commits: a breaking change is a major version, feat a minor one, the rest a patch.
next() {
  last=$(last_version)
  if [ -z "$last" ]; then
    echo v1.0.0
    return
  fi
  count=$(git rev-list --count --no-merges "$last..HEAD") || fail "cannot count the commits"
  [ "$count" -gt 0 ] || fail "no new commits since $last"
  subjects=$(git log --no-merges --format=%s "$last..HEAD") || fail "cannot read the commits"
  bodies=$(git log --no-merges --format=%b "$last..HEAD") || fail "cannot read the commits"
  IFS=. read -r major minor patch <<EOF
${last#v}
EOF
  if printf '%s\n' "$subjects" | grep -qE '^[a-zA-Z]+(\([^)]*\))?!:' ||
    printf '%s\n' "$bodies" | grep -qE '^BREAKING[ -]CHANGE: '; then
    echo "v$((major + 1)).0.0"
  elif printf '%s\n' "$subjects" | grep -qE '^feat(\([^)]*\))?:'; then
    echo "v$major.$((minor + 1)).0"
  else
    echo "v$major.$minor.$((patch + 1))"
  fi
}

summary() {
  last=$(last_version)
  commit=$(git rev-parse HEAD) || fail "no commit to release"
  log=$(git log --no-merges --format='%h %s' "${last:+$last..}HEAD") || fail "cannot read the commits"
  printf '## Publish %s\n\n- Commit: %s\n- Version before: %s\n\nCommits since then:\n\n' \
    "$1" "$commit" "${last:-none, this is the first}"
  # Anyone with a merged PR chooses these lines. Indented they are code, whatever is in them;
  # a carriage return would start a new line.
  printf '%s\n' "$log" | LC_ALL=C tr '\r' ' ' | LC_ALL=C cut -b 1-200 | LC_ALL=C sed 's/^/    /'
}

# Stops a mistake. What keeps the key from other code is the environment: see README.
onmain() {
  git merge-base --is-ancestor "$1^{commit}" refs/remotes/origin/main ||
    fail "the commit $1 is not on main"
}

check() {
  case $1 in *'
'*) fail "the tag is not vX.Y.Z" ;; esac
  printf '%s\n' "$1" | grep -qxE 'v[0-9]+\.[0-9]+\.[0-9]+' || fail "the tag $1 is not vX.Y.Z"
  [ -f "$public_key" ] || fail "No $public_key: the maintainer makes the key once, see README"
  # A private key here would be compiled into the published firmware.
  ! grep -q 'PRIVATE KEY' "$public_key" &&
    openssl pkey -pubin -in "$public_key" -text -noout 2>/dev/null | grep -q prime256v1 ||
    fail "$public_key is not a P-256 public key"
}

size() {
  # The smaller of the app slots: size is the fifth column of the partition table.
  slot=
  for bytes in $(awk -F '[ \t]*,[ \t]*' '$2 == "app" { print $5 }' partitions_fnk0104s.csv); do
    if [ -z "$slot" ] || [ $((bytes)) -lt "$slot" ]; then slot=$((bytes)); fi
  done
  [ -n "$slot" ] || fail "no app slot in partitions_fnk0104s.csv"
  used=$(size_of "$1")
  [ "$used" -le "$slot" ] || fail "$1 does not fit its slot: $used of $slot bytes"
}

build() {
  tag=$1 out=$2
  check "$tag"
  version=$(python3 scripts/version.py)
  [ "$version" = "$tag" ] || fail "this checkout builds as $version, not as $tag"
  pio run -e fnk0104s
  firmware=.pio/build/fnk0104s/firmware.bin
  size "$firmware"
  line=$(sed -n 2p "$public_key")
  [ -n "$line" ] && grep -qaF "$line" "$firmware" || fail "the public key is not in the firmware"
  mkdir -p "$out"
  cp "$firmware" "$out/firmware.bin"
  scripts/merge_image.sh "$out/firmware-usb.bin"
  python3 scripts/licenses.py "$out/LICENSES.txt"
}

# Runs nothing but the shell, git and openssl while it has the key.
sign() {
  tag=$1 folder=$2
  # Out of the environment first, so that no program started here gets it.
  key=${UPDATE_SIGNING_KEY:-}
  unset UPDATE_SIGNING_KEY
  onmain HEAD
  check "$tag"
  [ -n "$key" ] || fail "the secret UPDATE_SIGNING_KEY is empty, see README"
  bytes=$(size_of "$folder/firmware.bin")
  checksum=$(sha256 "$folder/firmware.bin")
  printf '{"version":"%s","size":%s,"sha256":"%s"}\n' "$tag" "$bytes" "$checksum" \
    >"$folder/manifest.json"
  # printf is part of the shell: the key is in no file and on no command line.
  printf '%s\n' "$key" |
    openssl dgst -sha256 -sign /dev/stdin -out "$folder/manifest.sig" "$folder/manifest.json" ||
    fail "openssl could not sign with UPDATE_SIGNING_KEY"
  verify "$folder"
}

# What a Device checks, so that a wrong secret cannot publish a Release every Device refuses.
verify() {
  openssl dgst -sha256 -verify "$public_key" -signature "$1/manifest.sig" "$1/manifest.json" \
    >/dev/null 2>&1 || fail "the signature does not match $public_key"
  bytes=$(size_of "$1/firmware.bin")
  checksum=$(sha256 "$1/firmware.bin")
  grep -qF "\"size\":$bytes,\"sha256\":\"$checksum\"" "$1/manifest.json" || fail "the firmware does not match the manifest"
}

publish() {
  tag=$1 folder=$2
  commit=$(git rev-parse HEAD) || fail "no commit to release"
  onmain "$commit"
  # Publishing makes the tag, but keeps one that is there already. Annotated tags list twice,
  # their commit last.
  remote=$(git ls-remote origin "refs/tags/$tag" "refs/tags/$tag^{}") ||
    fail "cannot ask origin for the tag $tag"
  tagged=$(printf '%s\n' "$remote" | tail -n 1 | cut -f 1)
  [ -z "$tagged" ] || [ "$tagged" = "$commit" ] || fail "$tag already exists on another commit"
  # releases/latest/download/ is what Devices ask. No releases is fine, a failed lookup is not.
  releases=$(gh release list --limit 1000 --json tagName,isDraft,isLatest \
    --jq '.[] | "\(.tagName) \(.isDraft) \(.isLatest)"') || fail "cannot list the releases"
  latest=$(echo "$releases" | awk '$3 == "true" { print $1 }')
  case $(echo "$releases" | awk -v tag="$tag" '$1 == tag { print $2 }') in
    *false*) fail "$tag is already published" ;;
    *true*) gh release delete "$tag" --yes ;;
  esac
  [ -z "$latest" ] ||
    [ "$(printf '%s\n%s\n' "$latest" "$tag" | sort -V | tail -n 1)" = "$tag" ] ||
    fail "$tag is not newer than the latest release, $latest"
  # The names never change. A Device sees nothing until all of them are uploaded.
  gh release create "$tag" --draft --target "$commit" --title "$tag" --generate-notes \
    "$folder/firmware.bin" "$folder/manifest.json" "$folder/manifest.sig" \
    "$folder/firmware-usb.bin" "$folder/LICENSES.txt" ||
    fail "no draft. If main changed .github/workflows since this run started, start a new run"
  gh release edit "$tag" --draft=false --latest
}

case ${1:-} in
  next | summary | onmain | check | build | size | sign | verify | publish) "$@" ;;
  *) fail "usage: see the top of scripts/release.sh" ;;
esac
