#pragma once

#include <string>

#include "board/backlight.h"
#include "board/board_selection.h"
#include "board/night_hours.h"

// How bright the screen is, in percent, and when it is night.
struct DisplaySettings {
  int dayBacklight = kDayBacklight;
  int nightBacklight = kNightBacklight;
  NightHours nightHours;
};

// A Device's Board Selection, the WiFi network it joins, and how its screen shows.
struct Settings {
  BoardSelection boardSelection;
  std::string wifiSsid;
  std::string wifiPassword;
  DisplaySettings display;
  std::string stationName;  // as picked in the Station search; "" if none was saved
};
