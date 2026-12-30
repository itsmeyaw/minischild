#pragma once

#include <string>

// An update runs on trial until it has joined WiFi; the bootloader goes back to the version before
// at any restart until then. What the Device stores about that, to never try such a version again.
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
  return record;
}
