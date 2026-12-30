#pragma once

#include <ArduinoJson.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <optional>
#include <string>
#include <vector>

#include "provider/departure_provider.h"
#include "provider/mvv/route_name.h"
#include "provider/mvv/station_name.h"

inline bool sameDeparture(const Departure& a, const Departure& b) {
  return a.scheduledDepartureTime == b.scheduledDepartureTime &&
         departureTime(a) == departureTime(b) && a.scheduleRelationship == b.scheduleRelationship &&
         a.routeShortName == b.routeShortName && a.tripHeadsign == b.tripHeadsign &&
         a.platformCode == b.platformCode;
}

// A Platform's name with single spaces only, so that one is not taken for two.
inline std::string mvvPlatform(std::string track) {
  track.erase(
      std::unique(track.begin(), track.end(), [](char a, char b) { return a == ' ' && b == ' '; }),
      track.end());
  if (!track.empty() && track.back() == ' ') track.pop_back();
  if (!track.empty() && track.front() == ' ') track.erase(0, 1);
  return track;
}

// Nothing for an entry without a readable time.
inline std::optional<Departure> toDeparture(JsonObjectConst dep) {
  int year, month, day, hour, minute, liveHour, liveMinute;
  if (sscanf(dep["departureDate"] | "", "%4d%2d%2d", &year, &month, &day) != 3 ||
      sscanf(dep["departurePlanned"] | "", "%d:%d", &hour, &minute) != 2) {
    return std::nullopt;
  }
  // The process TZ is Munich's (kMunichTimeZone), so mktime reads these as local time.
  tm scheduled{};
  scheduled.tm_year = year - 1900;
  scheduled.tm_mon = month - 1;
  scheduled.tm_mday = day;
  scheduled.tm_hour = hour;
  scheduled.tm_min = minute;
  scheduled.tm_isdst = -1;
  Departure d{};
  d.routeShortName = mvvRouteName(dep["line"]["number"] | "");
  d.tripHeadsign = dep["direction"] | "";
  d.platformCode = mvvPlatform(dep["track"] | "");
  d.scheduledDepartureTime = mktime(&scheduled);
  d.scheduleRelationship = ScheduleRelationship::NoData;
  const char* liveText = dep["departureLive"] | "";
  if (strstr(liveText, "entfällt")) {
    d.scheduleRelationship = ScheduleRelationship::Skipped;
  } else if (sscanf(liveText, "%d:%d", &liveHour, &liveMinute) == 2) {
    tm live = scheduled;
    live.tm_hour = liveHour;
    live.tm_min = liveMinute;
    live.tm_isdst = -1;
    time_t liveTime = mktime(&live);
    // The live time has no date: a 23:59 Departure delayed to 00:03 is on the next day.
    constexpr time_t kHalfDay = 12 * 60 * 60;
    if (liveTime - d.scheduledDepartureTime > kHalfDay) live.tm_mday -= 1;
    if (d.scheduledDepartureTime - liveTime > kHalfDay) live.tm_mday += 1;
    liveTime = mktime(&live);
    d.scheduleRelationship = ScheduleRelationship::Scheduled;
    d.departure =
        StopTimeEvent{liveTime, static_cast<int32_t>(liveTime - d.scheduledDepartureTime)};
  }
  return d;
}

inline FetchResult toDepartureBoard(JsonObjectConst root, time_t now) {
  const char* error = root["error"] | "";
  if (*error) return FetchError{std::string("MVV: ") + error};
  DepartureBoard board;
  board.timestamp = now;
  board.stopName = mvvStationName(root["departures"][0]["station"]["name"] | "");
  std::vector<Departure>& known = board.departures;
  for (JsonObjectConst dep : root["departures"].as<JsonArrayConst>()) {
    const std::optional<Departure> d = toDeparture(dep);
    // MVV sends some Departures twice, the same in every field.
    if (d && std::none_of(known.begin(), known.end(),
                          [&d](const Departure& other) { return sameDeparture(*d, other); })) {
      known.push_back(*d);
    }
  }
  return board;
}

// sent, if given, is set to how many Departures MVV sent, the exact duplicates included.
template <typename TInput>
FetchResult parseMvvDepartures(TInput&& input, time_t now, size_t* sent = nullptr) {
  JsonDocument filter;
  filter["error"] = true;
  filter["departures"][0]["line"]["number"] = true;
  filter["departures"][0]["direction"] = true;
  filter["departures"][0]["station"]["name"] = true;
  filter["departures"][0]["track"] = true;
  filter["departures"][0]["departureDate"] = true;
  filter["departures"][0]["departurePlanned"] = true;
  filter["departures"][0]["departureLive"] = true;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, input, DeserializationOption::Filter(filter));
  if (err) return FetchError{"MVV JSON: " + std::string(err.c_str())};
  if (sent) *sent = doc["departures"].size();
  return toDepartureBoard(doc.as<JsonObjectConst>(), now);
}
