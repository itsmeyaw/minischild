#include <Arduino.h>
#include <lvgl.h>

#include "board/backlight.h"
#include "device/backlight.h"
#include "device/lgfx_fnk0104s.h"
#include "setup.h"
#include "view/touchscreen/touchscreen_board_view.h"

namespace {
constexpr int32_t kWidth = 480;
constexpr int32_t kHeight = 320;
constexpr int32_t kBufferLines = 40;

LgfxFnk0104s lcd;
// In internal memory, where the SPI's DMA can read it.
alignas(4) uint16_t drawBuffer[kWidth * kBufferLines];

void flush(lv_display_t* display, const lv_area_t* area, uint8_t* pixels) {
  // The type tells LovyanGFX to swap the bytes for the panel.
  lcd.pushImage(area->x1, area->y1, lv_area_get_width(area), lv_area_get_height(area),
                reinterpret_cast<const lgfx::rgb565_t*>(pixels));
  lv_display_flush_ready(display);
}

void readTouch(lv_indev_t* /*input*/, lv_indev_data_t* data) {
  uint16_t x = 0;
  uint16_t y = 0;
  const bool touched = lcd.getTouch(&x, &y);
  data->state = touched ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  if (touched) data->point = {x, y};
}

uint32_t milliseconds() { return millis(); }
}  // namespace

void setBacklight(int percent) { lcd.setBrightness(backlightPercent(percent) * 255 / 100); }

TouchscreenBoardView& setupBoardView() {
  if (!lcd.init()) Serial.println("Display init failed");
  lcd.setRotation(1);  // landscape
  lv_init();
  lv_tick_set_cb(milliseconds);
  lv_display_t* display = lv_display_create(kWidth, kHeight);
  lv_display_set_buffers(display, drawBuffer, nullptr, sizeof(drawBuffer),
                         LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, flush);
  lv_indev_t* touch = lv_indev_create();
  lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(touch, readTouch);
  setBacklight(kDayBacklight);
  static TouchscreenBoardView view;
  return view;
}
