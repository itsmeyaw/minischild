# Devices install signed updates from GitHub Releases by themselves

A Device given to a friend must keep working when MVV changes its undocumented endpoints (ADR 0001), so it updates over WiFi without its owner doing anything. A version tag makes GitHub Actions build, sign and publish the firmware as a GitHub Release. Each night the Device looks for a newer version, checks its signature against the public key it was built with, installs it into the unused app slot and restarts. A new version that cannot join WiFi within 10 minutes is undone, because it could never be updated again, and is not tried a second time.

**Amended (2026-12):** the maintainer no longer pushes a version tag. Running the release workflow on `main` and approving it publishes the Release: the version comes from the commit messages, and publishing makes the tag. So the environment that holds the signing key is open to `main` only.

## Considered Options

- **HTTPS without a signature**: less to set up, but anyone who gains access to the GitHub account could install anything on every Device.
- **Ask the owner before installing**: puts a prompt on a display meant to stay quiet, and a Device nobody answers stays broken.
- **An own update server**: one more thing to run and pay for, with no gain over GitHub Releases.
- **USB only**: every Device would have to come back for each fix.

## Consequences

The private signing key lives in the repository's Actions secrets and needs a backup elsewhere. If it is lost, existing Devices can only be updated over USB. The signature protects updates over WiFi only: someone holding a Device can still flash it over USB.
