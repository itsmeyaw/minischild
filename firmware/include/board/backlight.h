#pragma once

#include <algorithm>
#include <array>

// The levels the owner can choose, in percent of the backlight's PWM: about even steps to the eye.
// Below the lowest the Device would look switched off; it is a guess until #96 measures it.
constexpr std::array<int, 9> kBacklightLevels{5, 8, 12, 20, 30, 45, 60, 80, 100};

// Screen brightness in percent, and the lowest that is used.
constexpr int kDayBacklight = 80;
constexpr int kNightBacklight = 20;
constexpr int kMinBacklight = kBacklightLevels.front();

inline int backlightPercent(int wanted) { return std::clamp(wanted, kMinBacklight, 100); }

// What sets the brightness of the screen.
class Backlight {
 public:
  virtual ~Backlight() = default;
  virtual void set(int percent) = 0;
};
