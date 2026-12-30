#pragma once

#include <memory>
#include <optional>

#include "board/backlight.h"
#include "board/board_controller.h"
#include "board/clock.h"
#include "network/wifi_radio.h"
#include "provider/setup_lookups.h"
#include "settings/settings_store.h"
#include "update/updater.h"
#include "util/job_runner.h"
#include "view/touchscreen/touchscreen_board_view.h"

// What the setup screens use to find, try and keep what the owner chooses.
struct SetupServices {
  SetupLookups& lookups;
  JobRunner& runner;  // the lookups run on it; the one the board gets its Departures through
  WifiRadio& wifi;
  SettingsStore& settings;
  Clock& clock;  // says whether it is night
  Backlight& backlight;
  Updater& updater;
};

// Setting up a Device on its touchscreen: a tap on the Departure Board leads to the settings,
// which are drawn over it. It dims the screen at night. With no Station stored this is the first
// start, which begins at WiFi and leads to the board. Make it once LVGL and a display are up; it
// must stay as long as LVGL runs, and every call of LVGL's be made from the same thread.
class SetupScreens {
 public:
  SetupScreens(const SetupServices& services, BoardController& controller,
               TouchscreenBoardView& board);
  SetupScreens(const SetupScreens&) = delete;
  SetupScreens& operator=(const SetupScreens&) = delete;
  SetupScreens(SetupScreens&&) = delete;
  SetupScreens& operator=(SetupScreens&&) = delete;
  ~SetupScreens();

  // Whether a setup screen is showing.
  bool isOpen() const;

  // Whether no Station was chosen yet: there is no board to fetch or to return to.
  bool isFirstStart() const;

  // Whether there is a saved network to stay on: none before the first is joined, and not while
  // another is being chosen.
  bool keepsNetwork() const;

  // Whether a restart for an update would interrupt nothing the owner is doing: no setup screen is
  // open, or the one that told about the update.
  bool mayRestart() const;

  // Returns the error of a lookup that failed since the last call, for logging.
  std::optional<FetchError> takeError();

 private:
  class Screens;
  std::unique_ptr<Screens> screens_;
};
