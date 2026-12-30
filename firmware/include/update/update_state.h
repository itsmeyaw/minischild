#pragma once

// Where the Device is with updates, or how the last check ended.
enum class UpdateState {
  Development,  // not a release build, so it never checks
  NoKey,        // built without a public key, so it never checks
  Idle,         // nothing was checked since the start
  OnTrial,      // the running version is not kept yet, so nothing is installed over the one before
  Checking,
  UpToDate,
  NothingPublished,
  Undone,  // the latest version failed here before, only the button installs it
  Installing,
  Installed,  // a restart starts the new version
  Unreachable,
  NotSigned,
  Unreadable,  // signed, but this version cannot read the manifest
  TooBig,
  Interrupted,  // the download ended early
  Damaged,      // the download is not what the manifest says
  NotSaved,
};
