#pragma once

#include <ctime>

#include "board/clock.h"

// The daily period in which the Device dims its screen. Start and end are minutes after midnight
// in Munich, on the half hour, and never equal.
struct NightHours {
  bool on = true;
  int start = 22 * 60;
  int end = 7 * 60;
};
