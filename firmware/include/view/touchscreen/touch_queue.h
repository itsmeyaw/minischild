#pragma once

#include <lvgl.h>

#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>

// Touches on their way from whoever reads the chip to LVGL, which reads nothing while it draws.
// Every press and release arrives, in order; of a finger's moves in between, the latest.
class TouchQueue {
 public:
  // Makes LVGL's touch input, fed by this queue, which must outlive it.
  lv_indev_t* addInput();

  // From the reading side, every few milliseconds, which may be another thread. x and y count only
  // while touched; time is that of lv_tick_get(). A release counts once two reads in a row say so.
  void sample(bool touched, int32_t x, int32_t y, uint32_t time);

 private:
  struct Touch {
    bool pressed = false;
    bool move = false;  // the finger was down already
    int32_t x = 0;
    int32_t y = 0;
    uint32_t time = 0;
  };

  void read(lv_indev_data_t* data);

  std::mutex mutex_;
  std::deque<Touch> waiting_;
  Touch sampled_;                   // the last one queued
  Touch current_;                   // the last one LVGL got
  std::optional<uint32_t> lifted_;  // the first read without a touch, not yet a release
};
