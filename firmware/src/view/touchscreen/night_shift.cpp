#include "night_shift.h"

#include <lvgl.h>

namespace {
constexpr uint32_t kAwakeTime = 30 * 1000;  // ms after the last touch before it is night again
}  // namespace

NightShift::NightShift(Clock& clock, Backlight& backlight, TouchscreenBoardView& board)
    : clock_(clock), backlight_(backlight), board_(board), startedAt_(lv_tick_get()) {}

void NightShift::update(const DisplaySettings& display, bool inUse, std::optional<int> preview) {
  const uint32_t idle = lv_display_get_inactive_time(nullptr);
  // LVGL counts its own start as a touch: only one since this was made wakes the screen.
  const bool touched = idle < kAwakeTime && idle < lv_tick_elaps(startedAt_);
  night_ = !inUse && !touched && isNight(display.nightHours, clock_.now());
  board_.setNight(night_);
  const int percent = preview.value_or(night_ ? display.nightBacklight : display.dayBacklight);
  if (percent == percent_) return;
  percent_ = percent;
  backlight_.set(percent);
}
