#pragma once

#include <optional>

#include "board/backlight.h"
#include "board/clock.h"
#include "settings/settings.h"
#include "view/touchscreen/touchscreen_board_view.h"

// Sets the screen's brightness, and the colours of the board, for the time of day. While the owner
// is at the screen it is day. Uses LVGL's idea of the last touch: make it after the display.
class NightShift {
 public:
  NightShift(Clock& clock, Backlight& backlight, TouchscreenBoardView& board);

  // Call often. inUse keeps it day beyond the time a touch does, and preview sets the level while
  // one is being chosen.
  void update(const DisplaySettings& display, bool inUse, std::optional<int> preview);

  // Whether the screen shows its night look.
  bool isNightLook() const { return night_; }

 private:
  Clock& clock_;
  Backlight& backlight_;
  TouchscreenBoardView& board_;
  uint32_t startedAt_;
  std::optional<int> percent_;  // as last set
  bool night_ = false;
};
