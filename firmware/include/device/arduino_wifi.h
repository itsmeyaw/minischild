#pragma once

#include <Arduino.h>
#include <esp_event.h>

#include <mutex>
#include <optional>
#include <string>

#include "network/wifi_radio.h"

// The ESP32's WiFi. Make it in setup(), before anything else uses the WiFi.
class ArduinoWifi : public WifiRadio {
 public:
  ArduinoWifi();
  ArduinoWifi(const ArduinoWifi&) = delete;
  ArduinoWifi& operator=(const ArduinoWifi&) = delete;
  ArduinoWifi(ArduinoWifi&&) = delete;
  ArduinoWifi& operator=(ArduinoWifi&&) = delete;
  ~ArduinoWifi() override = default;

  void scan() override;
  std::optional<WifiScan> scanned() override;
  void join(const std::string& name, const std::string& password) override;
  std::optional<JoinResult> joinResult() override;
  void use(const std::string& name, const std::string& password) override;
  std::string joined() override;

 private:
  void heard(esp_event_base_t base, int32_t event, const void* data);
  bool startScan_ = false;  // the scan could not start yet
  bool unsettled_ = false;  // a join was begun and has not succeeded
  // The events of the WiFi come from another task.
  std::mutex mutex_;
  std::string joining_;     // the name being tried, "" for none
  bool counting_ = false;   // the events now are those of this try
  bool addressed_ = false;  // this try was given an IP address
  std::optional<JoinResult> failure_;
};
