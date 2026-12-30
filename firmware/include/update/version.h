#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>

// Major, minor and patch of a release, compared in this order.
using ReleaseVersion = std::array<uint32_t, 3>;

// The numbers of a tag vX.Y.Z, or nullopt for anything else, like a development build's version.
inline std::optional<ReleaseVersion> releaseVersion(const std::string& text) {
  ReleaseVersion version{};
  size_t at = 0;
  for (size_t part = 0; part < version.size(); part++) {
    if (at >= text.size() || text[at] != (part == 0 ? 'v' : '.')) return std::nullopt;
    const size_t start = ++at;
    while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
      version[part] = version[part] * 10 + (text[at++] - '0');
    }
    // More than nine digits would not fit.
    if (at == start || at - start > 9) return std::nullopt;
  }
  if (at != text.size()) return std::nullopt;
  return version;
}

// Whether both are releases and candidate is the later one.
inline bool isNewer(const std::string& candidate, const std::string& than) {
  const auto offered = releaseVersion(candidate);
  const auto running = releaseVersion(than);
  return offered && running && *offered > *running;
}
