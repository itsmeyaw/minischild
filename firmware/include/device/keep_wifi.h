#pragma once

#include <Arduino.h>
#include <WiFi.h>

#include "board/connection_watchdog.h"

// Call from loop(). The core's auto-reconnect gives up after some disconnect reasons, so retry too.
inline void keepWifi(ConnectionWatchdog& watchdog, bool mayRestart) {
  switch (watchdog.check(WiFi.status() == WL_CONNECTED, millis(), mayRestart)) {
    case WatchdogAction::Reconnect:
      Serial.println("WiFi down, reconnecting");
      WiFi.reconnect();
      break;
    case WatchdogAction::Restart:
      Serial.println("WiFi down too long, restarting");
      ESP.restart();
      break;
    case WatchdogAction::None:
      break;
  }
}
