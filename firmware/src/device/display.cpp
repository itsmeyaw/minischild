#include <Arduino.h>
#include <lvgl.h>

#include "board/backlight.h"
#include "device/backlight.h"
#include "device/lgfx_fnk0104s.h"
#include "setup.h"
#include "view/touchscreen/touch_queue.h"
#include "view/touchscreen/touchscreen_board_view.h"

namespace {
constexpr int32_t kWidth = 480;
constexpr int32_t kHeight = 320;
constexpr int32_t kBufferLines = 40;
constexpr uint32_t kTouchEveryMs = 10;
constexpr uint32_t kTouchStack = 4096;

LgfxFnk0104s lcd;
// In internal memory, where the SPI's DMA can read it.
alignas(4) uint16_t drawBuffer[kWidth * kBufferLines];
TouchQueue touches;

void flush(lv_display_t* display, const lv_area_t* area, uint8_t* pixels) {
  // The type tells LovyanGFX to swap the bytes for the panel.
  lcd.pushImage(area->x1, area->y1, lv_area_get_width(area), lv_area_get_height(area),
                reinterpret_cast<const lgfx::rgb565_t*>(pixels));
  lv_display_flush_ready(display);
}

// Its own task above loop(), so that a touch is seen while LVGL draws. It alone uses the chip's
// I2C.
void readTouch(void* /*unused*/) {
  for (;;) {
    uint16_t x = 0;
    uint16_t y = 0;
    const bool touched = lcd.getTouch(&x, &y);
    touches.sample(touched, x, y, millis());
    vTaskDelay(pdMS_TO_TICKS(kTouchEveryMs));
  }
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
  touches.addInput();
  if (xTaskCreatePinnedToCore(readTouch, "touch", kTouchStack, nullptr,
                              uxTaskPriorityGet(nullptr) + 1, nullptr,
                              xPortGetCoreID()) != pdPASS) {
    Serial.println("Touch init failed");
  }
  setBacklight(kDayBacklight);
  static TouchscreenBoardView view;
  return view;
}
