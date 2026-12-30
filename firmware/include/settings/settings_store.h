#pragma once

#include <optional>
#include <string>
#include <utility>
#include <variant>

#include "settings/settings.h"
#include "settings/settings_codec.h"
#include "util/wipe.h"

// Raw non-volatile storage of the one settings document.
class SettingsBackend {
 public:
  virtual ~SettingsBackend() = default;
  // The stored document, or nullopt when nothing is stored.
  virtual std::optional<std::string> read() = 0;
  // False when the document could not be stored.
  virtual bool write(const std::string& document) = 0;
};

// The stored settings, or the defaults while nothing is stored.
class SettingsStore {
 public:
  SettingsStore(SettingsBackend& backend, Settings defaults)
      : backend_(backend), defaults_(std::move(defaults)) {}

  Settings load() const {
    std::optional<std::string> stored = backend_.read();
    if (!stored) return defaults_;
    SettingsResult result = decodeSettings(*stored);
    if (std::holds_alternative<SettingsError>(result)) return defaults_;
    return std::get<Settings>(result);
  }

  // False also for settings that would not load again, as that would look like a new Device.
  bool save(const Settings& settings) {
    const std::string document = encodeSettings(settings);
    SettingsResult loaded = decodeSettings(document);
    auto* readable = std::get_if<Settings>(&loaded);
    if (!readable) return false;
    wipe(readable->wifiPassword);
    return backend_.write(document);
  }

 private:
  SettingsBackend& backend_;
  Settings defaults_;
};
