#pragma once
#include <ctime>

// Munich time as a POSIX TZ rule, so that it needs no time zone database.
constexpr const char* kMunichTimeZone = "CET-1CEST,M3.5.0,M10.5.0/3";

class Clock {
 public:
  virtual ~Clock() = default;
  virtual time_t now() = 0;
};

class SystemClock : public Clock {
 public:
  time_t now() override { return time(nullptr); }
};
