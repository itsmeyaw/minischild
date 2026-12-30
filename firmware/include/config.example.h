#pragma once

#include <string>
#include <vector>

// Copy this file to config.h, which is git-ignored.

// WiFi the Device joins at boot.
constexpr const char* WIFI_SSID = "your-ssid";
constexpr const char* WIFI_PASSWORD = "your-password";

// Station global ID and the Route Directions (MVV "stateless" IDs) to show. Find both via
// https://www.mvv-muenchen.de/?eID=departuresFinder&action=available_lines&stop_id=de%3A09162%3A2
// Leave ROUTE_DIRECTION_IDS empty ({}) to show all Routes at the Station.
constexpr const char* STATION_ID = "de:09162:2";
inline const std::vector<std::string> ROUTE_DIRECTION_IDS = {"ddb:920S1: :H:j26"};
// Platforms to show, matched by exact text as the provider names them (e.g. "2", "U-Bahn Gleis 1").
// Leave empty ({}) to show every Platform; when set, Departures without a Platform are hidden.
inline const std::vector<std::string> PLATFORMS = {};
