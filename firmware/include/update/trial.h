#pragma once

#include <cstdint>
#include <optional>
#include <string>

// An update runs on trial until it is kept; the bootloader goes back to the version before at any
// restart until then.

// When to keep it: 2 minutes after it first joined WiFi, and on WiFi then.
class TrialClock {
 public:
  // Call often, with millis().
  bool keeps(uint32_t now, bool onWifi) {
    if (!joined_ && onWifi) joined_ = now;
    return joined_ && onWifi && now - *joined_ >= kOnWifi;
  }

 private:
  static constexpr uint32_t kOnWifi = 2 * 60 * 1000;  // ms
  std::optional<uint32_t> joined_;
};

// What the Device stores about trials, to never try an undone version again.
struct TrialRecord {
  std::string trying;  // installed and not confirmed, "" for none
  std::string failed;  // the last one that was undone, "" for none
};

// The record after a start of version running. onTrial: it still has to be confirmed.
inline TrialRecord atStart(TrialRecord record, const std::string& running, bool onTrial) {
  if (onTrial) {
    record.trying = running;
  } else if (!record.trying.empty()) {
    if (record.trying != running) record.failed = record.trying;
    record.trying.clear();
  }
  // An undone one that was installed again by hand, and works.
  if (!onTrial && record.failed == running) record.failed.clear();
  return record;
}
