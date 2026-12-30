#pragma once

#include <cstdint>
#include <ctime>
#include <optional>

// When a Device looks for an update by itself: shortly after its start, then once a day at a
// minute between 03:00 and 04:00 local time, a new minute each day.
class UpdateSchedule {
 public:
  // Whether to check now. Call only with a set clock and when a check may start: saying yes counts
  // as checked, however the check ends. random picks the next minute.
  bool due(time_t now, uint32_t random) {
    // The WiFi is still joining right after a restart.
    if (!next_) next_ = now + kAfterStart;
    if (now < *next_) return false;
    next_ = nextNight(now, static_cast<int>(random % 60));
    return true;
  }

 private:
  static constexpr time_t kAfterStart = 60;
  static constexpr int kHour = 3;

  // Today's if the hour has not begun, else tomorrow's. 03:00 to 04:00 is there once on every
  // day, also on those where summer time starts or ends.
  static time_t nextNight(time_t now, int minute) {
    tm local{};
    localtime_r(&now, &local);
    if (local.tm_hour >= kHour) local.tm_mday++;
    local.tm_hour = kHour;
    local.tm_min = minute;
    local.tm_sec = 0;
    local.tm_isdst = -1;
    return mktime(&local);
  }

  std::optional<time_t> next_;
};
