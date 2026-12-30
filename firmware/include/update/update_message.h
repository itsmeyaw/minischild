#pragma once

#include <string>

#include "update/updater.h"

// What the update screen says, also in the log.
struct UpdateMessage {
  std::string text;
  std::string detail;
  bool warn = false;
};

inline UpdateMessage updateMessage(const UpdateStatus& status) {
  switch (status.state) {
    case UpdateState::Development:
      return {"Development build", "It does not update over WiFi"};
    case UpdateState::NoKey:
      return {"Built without an update key", "It does not update over WiFi"};
    case UpdateState::Idle:
      return {};
    case UpdateState::OnTrial:
      return {"Trying out " + status.version, "It is kept after 2 minutes on WiFi"};
    case UpdateState::Checking:
      return {"Checking\u2026", ""};
    case UpdateState::UpToDate:
      return {"Up to date", ""};
    case UpdateState::NothingPublished:
      return {"No update published yet", ""};
    case UpdateState::Undone:
      return {status.version + " didn't work and was undone", "It will not be tried again", true};
    case UpdateState::Installing:
    case UpdateState::Installed:
      return {"Installing " + status.version + "\u2026", "The Device restarts by itself"};
    case UpdateState::Unreachable:
      return {"Could not check", "No connection to the update server", true};
    case UpdateState::NotSigned:
      return {"Update refused", "It is not signed by the maker", true};
    case UpdateState::Unreadable:
      return {"Update refused", "This version cannot read it", true};
    case UpdateState::TooBig:
      return {"Update refused", "It is too large for this Device", true};
    case UpdateState::Interrupted:
      return {"Update failed", "The download stopped", true};
    case UpdateState::Damaged:
      return {"Update failed", "The download was damaged", true};
    case UpdateState::NotSaved:
      return {"Update failed", "It could not be saved", true};
  }
  return {};
}
