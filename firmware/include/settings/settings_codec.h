#pragma once

#include <ArduinoJson.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "settings/settings.h"

// An NVS string holds 4000 bytes, and needs that much free in one page.
constexpr size_t kMaxSettingsDocumentSize = 3500;
constexpr size_t kMaxWifiSsidSize = 32;
constexpr size_t kMaxWifiPasswordSize = 64;

struct SettingsError {
  std::string message;
};

using SettingsResult = std::variant<Settings, SettingsError>;

namespace settings_codec {

inline bool readStrings(JsonVariantConst value, std::vector<std::string>& out) {
  if (!value.is<JsonArrayConst>()) return false;
  for (JsonVariantConst item : value.as<JsonArrayConst>()) {
    if (!item.is<const char*>()) return false;
    out.push_back(item.as<std::string>());
  }
  return true;
}

inline void writeStrings(JsonArray array, const std::vector<std::string>& strings) {
  for (const std::string& s : strings) array.add(s);
}

// What cannot be read falls back to the default: brightness and Night Hours are not worth losing
// the rest for.
inline int readLevel(JsonVariantConst value, int fallback) {
  return value.is<int>() ? backlightPercent(value.as<int>()) : fallback;
}

inline bool isHalfHour(int minute) { return minute >= 0 && minute < 24 * 60 && minute % 30 == 0; }

inline DisplaySettings readDisplay(JsonObjectConst root) {
  DisplaySettings display;
  display.dayBacklight = readLevel(root["dayLevel"], display.dayBacklight);
  display.nightBacklight = readLevel(root["nightLevel"], display.nightBacklight);
  NightHours& hours = display.nightHours;
  hours.on = !(root["nightOff"] | false);
  const int start = root["nightStart"] | hours.start;
  const int end = root["nightEnd"] | hours.end;
  if (isHalfHour(start) && isHalfHour(end) && start != end) {
    hours.start = start;
    hours.end = end;
  }
  return display;
}

// Only what differs from the defaults: while nothing was changed here, the document stays as
// firmware that knows none of this wrote it, to which an update can be undone.
inline void writeDisplay(JsonDocument& doc, const DisplaySettings& display) {
  const DisplaySettings defaults;
  if (display.dayBacklight != defaults.dayBacklight) doc["dayLevel"] = display.dayBacklight;
  if (display.nightBacklight != defaults.nightBacklight) doc["nightLevel"] = display.nightBacklight;
  const NightHours& hours = display.nightHours;
  if (!hours.on) doc["nightOff"] = true;
  if (hours.start != defaults.nightHours.start) doc["nightStart"] = hours.start;
  if (hours.end != defaults.nightHours.end) doc["nightEnd"] = hours.end;
}

inline std::string serialize(const JsonDocument& doc) {
  std::string out;
  serializeJson(doc, out);
  return out;
}

}  // namespace settings_codec

inline SettingsResult decodeSettings(std::string_view json) {
  if (json.size() > kMaxSettingsDocumentSize) return SettingsError{"settings over 3500 bytes"};
  JsonDocument doc;
  if (deserializeJson(doc, json)) return SettingsError{"settings are not JSON"};
  auto root = doc.as<JsonObjectConst>();
  if (root.isNull()) return SettingsError{"settings are not an object"};

  Settings settings;
  // Empty until a Station is chosen, which is after the WiFi.
  settings.boardSelection.stationId = root["stationId"] | "";
  if (!settings_codec::readStrings(root["routeDirectionIds"],
                                   settings.boardSelection.routeDirectionIds)) {
    return SettingsError{"routeDirectionIds must be an array of strings"};
  }
  if (!settings_codec::readStrings(root["platforms"], settings.boardSelection.platforms)) {
    return SettingsError{"platforms must be an array of strings"};
  }
  settings.wifiSsid = root["wifiSsid"] | "";
  if (settings.wifiSsid.empty() || settings.wifiSsid.size() > kMaxWifiSsidSize) {
    return SettingsError{"wifiSsid must be 1-32 bytes"};
  }
  if (!root["wifiPassword"].isNull() && !root["wifiPassword"].is<const char*>()) {
    return SettingsError{"wifiPassword must be a string"};
  }
  settings.wifiPassword = root["wifiPassword"] | "";
  if (settings.wifiPassword.size() > kMaxWifiPasswordSize) {
    return SettingsError{"wifiPassword over 64 bytes"};
  }
  settings.display = settings_codec::readDisplay(root);
  settings.stationName = root["stationName"] | "";
  return settings;
}

inline std::string encodeSettings(const Settings& settings) {
  JsonDocument doc;
  doc["stationId"] = settings.boardSelection.stationId;
  settings_codec::writeStrings(doc["routeDirectionIds"].to<JsonArray>(),
                               settings.boardSelection.routeDirectionIds);
  settings_codec::writeStrings(doc["platforms"].to<JsonArray>(), settings.boardSelection.platforms);
  doc["wifiSsid"] = settings.wifiSsid;
  doc["wifiPassword"] = settings.wifiPassword;
  settings_codec::writeDisplay(doc, settings.display);
  if (!settings.stationName.empty()) doc["stationName"] = settings.stationName;
  return settings_codec::serialize(doc);
}
