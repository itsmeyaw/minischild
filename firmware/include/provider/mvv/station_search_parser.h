#pragma once

#include <ArduinoJson.h>

#include <string>
#include <vector>

#include "provider/mvv/station_name.h"
#include "provider/setup_lookups.h"

// Keeps the Stations only: the finder also knows streets, suburbs and points of interest.
inline StationSearchResult toStations(JsonObjectConst root) {
  // Without the list it is not the finder that answered, so it is no empty result.
  if (!root["locations"].is<JsonArrayConst>()) return FetchError{"MVV: no stop list"};
  std::vector<Station> stations;
  for (JsonObjectConst location : root["locations"].as<JsonArrayConst>()) {
    const std::string type = location["type"] | "";
    const char* id = location["id"] | "";
    if (type != "stop" || !(location["isGlobalId"] | false) || !*id) continue;
    const std::string name = mvvStationName(location["name"] | "");
    if (!name.empty()) stations.push_back({id, name});
  }
  return stations;
}

template <typename TInput>
StationSearchResult parseMvvStationSearch(TInput&& input) {
  JsonDocument filter;
  filter["locations"][0]["id"] = true;
  filter["locations"][0]["name"] = true;
  filter["locations"][0]["type"] = true;
  filter["locations"][0]["isGlobalId"] = true;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, input, DeserializationOption::Filter(filter));
  if (err) return FetchError{"MVV JSON: " + std::string(err.c_str())};
  return toStations(doc.as<JsonObjectConst>());
}
