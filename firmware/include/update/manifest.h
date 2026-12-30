#pragma once

#include <ArduinoJson.h>

#include <cstddef>
#include <optional>
#include <string>

#include "update/version.h"

// What a Release says about its firmware.bin, in manifest.json (scripts/release.sh).
struct Manifest {
  std::string version;
  size_t size = 0;
  std::string sha256;  // 64 hex digits
};

// Believe it only after its signature has been checked.
inline std::optional<Manifest> parseManifest(const std::string& document) {
  JsonDocument doc;
  if (deserializeJson(doc, document)) return std::nullopt;
  if (!doc["version"].is<const char*>() || !doc["size"].is<size_t>() ||
      !doc["sha256"].is<const char*>()) {
    return std::nullopt;
  }
  Manifest manifest{doc["version"].as<std::string>(), doc["size"].as<size_t>(),
                    doc["sha256"].as<std::string>()};
  if (!releaseVersion(manifest.version) || manifest.size == 0 || manifest.sha256.size() != 64 ||
      manifest.sha256.find_first_not_of("0123456789abcdef") != std::string::npos) {
    return std::nullopt;
  }
  return manifest;
}
