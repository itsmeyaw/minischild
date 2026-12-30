#pragma once

enum class WatchdogAction { None, Reconnect, Restart };

constexpr unsigned long kReconnectEvery = 30UL * 1000;  // retry WiFi this often while it is down
// WiFi down this long → restart, as a last resort for a stuck driver
constexpr unsigned long kRestartAfter = 10UL * 60 * 1000;

class ConnectionWatchdog {
 public:
  // Decides how to recover WiFi; call from loop() with millis(). A restart that may not happen yet
  // is asked for as soon as it may.
  WatchdogAction check(bool connected, unsigned long nowMs, bool mayRestart) {
    if (connected) {
      down_ = false;
      return WatchdogAction::None;
    }
    if (!down_) {
      down_ = true;
      outageStart_ = nowMs;
      lastAttempt_ = nowMs;
      return WatchdogAction::None;
    }
    if (mayRestart && nowMs - outageStart_ >= kRestartAfter) return WatchdogAction::Restart;
    if (nowMs - lastAttempt_ >= kReconnectEvery) {
      lastAttempt_ = nowMs;
      return WatchdogAction::Reconnect;
    }
    return WatchdogAction::None;
  }

 private:
  bool down_ = false;
  unsigned long outageStart_ = 0;
  unsigned long lastAttempt_ = 0;
};
