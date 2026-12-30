#pragma once

#include <ctime>
#include <string>

#include "board/clock.h"

// The daily period in which the Device dims its screen. Start and end are minutes after midnight
// in Munich, on the half hour, and never equal.
struct NightHours {
  bool on = true;
  int start = 22 * 60;
  int end = 7 * 60;
};

// Whether now is within the hours, as the clock on the wall has it. Not while the time is unknown.
inline bool isNight(const NightHours& hours, time_t now) {
  if (!hours.on || !clockIsSet(now)) return false;
  std::tm local{};
  localtime_r(&now, &local);
  const int minute = local.tm_hour * 60 + local.tm_min;
  const bool afterStart = minute >= hours.start;
  const bool beforeEnd = minute < hours.end;
  return hours.start < hours.end ? afterStart && beforeEnd : afterStart || beforeEnd;
}

// "07:00", for minutes after midnight.
inline std::string timeOfDay(int minutes) {
  const auto twoDigits = [](int number) {
    return std::string{static_cast<char>('0' + number / 10), static_cast<char>('0' + number % 10)};
  };
  return twoDigits(minutes / 60) + ":" + twoDigits(minutes % 60);
}
