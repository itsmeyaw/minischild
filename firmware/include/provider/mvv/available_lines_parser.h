#pragma once

#include <ArduinoJson.h>

#include <algorithm>
#include <string>
#include <variant>
#include <vector>

#include "provider/mvv/route_name.h"
#include "provider/setup_lookups.h"

// The last part of a Route Direction's ID changes with the timetable, and MVV answers without it.
inline std::string withoutTimetablePart(const std::string& id) {
  return id.substr(0, id.rfind(':'));
}

inline RouteDirectionListResult toRouteDirections(JsonObjectConst root) {
  const char* error = root["error"] | "";
  if (*error) return FetchError{std::string("MVV: ") + error};
  // Without the list it is not MVV's answer about this Station, so it is no empty result.
  if (!root["lines"].is<JsonArrayConst>()) return FetchError{"MVV: no line list"};
  std::vector<RouteDirection> list;
  for (JsonObjectConst line : root["lines"].as<JsonArrayConst>()) {
    const std::string stateless = line["stateless"] | "";
    if (stateless.empty()) continue;
    const std::string id = withoutTimetablePart(stateless);
    // Around a timetable change, the old and the new one would show as the same row twice.
    if (std::any_of(list.begin(), list.end(),
                    [&id](const RouteDirection& listed) { return listed.id == id; })) {
      continue;
    }
    list.push_back({id, mvvRouteName(line["number"] | ""), line["direction"] | ""});
  }
  return list;
}

template <typename TInput>
RouteDirectionListResult parseMvvAvailableLines(TInput&& input) {
  JsonDocument filter;
  filter["error"] = true;
  filter["lines"][0]["number"] = true;
  filter["lines"][0]["direction"] = true;
  filter["lines"][0]["stateless"] = true;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, input, DeserializationOption::Filter(filter));
  if (err) return FetchError{"MVV JSON: " + std::string(err.c_str())};
  return toRouteDirections(doc.as<JsonObjectConst>());
}
