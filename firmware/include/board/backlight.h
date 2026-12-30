#pragma once

#include <algorithm>

// Screen brightness in percent. Below the lowest level the Device would look switched off.
constexpr int kDayBacklight = 80;
constexpr int kNightBacklight = 20;
constexpr int kMinBacklight = 5;

inline int backlightPercent(int wanted) { return std::clamp(wanted, kMinBacklight, 100); }

// What sets the brightness of the screen.
class Backlight {
 public:
  virtual ~Backlight() = default;
  virtual void set(int percent) = 0;
};
