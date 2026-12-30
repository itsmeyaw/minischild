#pragma once
#include <ctime>

// Munich time as a POSIX TZ rule, so that it needs no time zone database.
constexpr const char* kMunichTimeZone = "CET-1CEST,M3.5.0,M10.5.0/3";

// The ESP32 counts from 1970 until it hears the time over the network.
inline bool clockIsSet(time_t now) { return now >= 1767225600; }  // 1 Jan 2026

class Clock {
 public:
  virtual ~Clock() = default;
  virtual time_t now() = 0;
};

class SystemClock : public Clock {
 public:
  time_t now() override { return time(nullptr); }
};
