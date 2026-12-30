#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

// Freenove FNK0104S: a 4.0" ST7796 panel on SPI without MISO, an FT6336U touch chip on I2C.
constexpr uint32_t kDisplayWriteHz = 40000000;
// The manufacturer's setup of the panel: inverted, and BGR, which is rgb_order false.
constexpr bool kPanelRgbOrder = false;
constexpr bool kPanelInverted = true;

class LgfxFnk0104s : public lgfx::LGFX_Device {
 public:
  LgfxFnk0104s() {
    // Dark until a level is set: the library's own half would light up a bedroom at night.
    _brightness = 0;
    setUpBus();
    setUpPanel();
    setUpBacklight();
    setUpTouch();
    setPanel(&panel_);
  }

 private:
  void setUpBus() {
    auto config = bus_.config();
    config.spi_host = SPI2_HOST;
    config.freq_write = kDisplayWriteHz;
    config.pin_sclk = 12;
    config.pin_mosi = 11;
    config.pin_miso = -1;
    config.pin_dc = 46;
    config.dma_channel = SPI_DMA_CH_AUTO;
    bus_.config(config);
    panel_.setBus(&bus_);
  }

  void setUpPanel() {
    auto config = panel_.config();
    config.pin_cs = 10;
    config.pin_rst = -1;
    config.panel_width = 320;
    config.panel_height = 480;
    config.readable = false;
    config.rgb_order = kPanelRgbOrder;
    config.invert = kPanelInverted;
    panel_.config(config);
  }

  void setUpBacklight() {
    auto config = light_.config();
    config.pin_bl = 45;
    config.freq = 5000;
    config.pwm_channel = 7;
    light_.config(config);
    panel_.setLight(&light_);
  }

  void setUpTouch() {
    auto config = touch_.config();
    config.i2c_port = 0;
    config.i2c_addr = 0x38;
    config.pin_sda = 16;
    config.pin_scl = 15;
    config.pin_int = 17;
    config.pin_rst = 18;
    config.freq = 400000;
    // Not on the panel's bus. Said, or a read from another task would end the panel's transaction.
    config.bus_shared = false;
    config.x_min = 0;
    config.x_max = 319;
    config.y_min = 0;
    config.y_max = 479;
    touch_.config(config);
    panel_.setTouch(&touch_);
  }

  lgfx::Panel_ST7796 panel_;
  lgfx::Bus_SPI bus_;
  lgfx::Light_PWM light_;
  lgfx::Touch_FT5x06 touch_;
};
