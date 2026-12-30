#pragma once

#include <esp_timer.h>

#include <string>

#include "update/update_source.h"

// The latest Release on GitHub and the unused app slot of the ESP32.
class ArduinoUpdateSource : public UpdateSource {
 public:
  File fetch(const char* name, size_t most) override;
  bool isSigned(const std::string& document, const std::string& signature) override;
  size_t slotSize() override;
  UpdateState install(const Manifest& manifest) override;
};

// The trial of a version that was installed over WiFi: unless it is confirmed within 10 minutes of
// its start, or after any restart before that, the version before comes back.
class UpdateTrial {
 public:
  // First thing in setup(). Returns the version that was undone on this Device, "" for none.
  std::string begin(const std::string& running);
  bool onTrial() const { return onTrial_; }
  // Keeps this version. Call once it has joined WiFi.
  void confirm();

 private:
  bool onTrial_ = false;
  esp_timer_handle_t undo_ = nullptr;
};
