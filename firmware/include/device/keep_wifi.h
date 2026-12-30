#pragma once

#include <Arduino.h>
#include <WiFi.h>

#include "board/connection_watchdog.h"

// Call from loop(). The core's auto-reconnect gives up after some disconnect reasons, so retry too.
// Without a network to keep, this is not an outage.
inline void keepWifi(ConnectionWatchdog& watchdog, bool keepsNetwork, bool mayRestart) {
  const bool down = keepsNetwork && WiFi.status() != WL_CONNECTED;
  switch (watchdog.check(!down, millis(), mayRestart)) {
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
