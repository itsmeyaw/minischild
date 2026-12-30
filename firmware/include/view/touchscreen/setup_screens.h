#pragma once

#include <memory>
#include <optional>

#include "board/board_controller.h"
#include "provider/setup_lookups.h"
#include "settings/settings_store.h"
#include "util/job_runner.h"
#include "view/touchscreen/touchscreen_board_view.h"

// Setting up a Device on its touchscreen: a tap on the Departure Board leads to the settings,
// which are drawn over it. Make it once LVGL and a display are up; it must stay as long as LVGL
// runs, and every call of LVGL's be made from the same thread.
class SetupScreens {
 public:
  // The lookups run on runner, which must be the one board gets its Departures through.
  SetupScreens(SetupLookups& lookups, JobRunner& runner, SettingsStore& settings,
               BoardController& controller, TouchscreenBoardView& board);
  SetupScreens(const SetupScreens&) = delete;
  SetupScreens& operator=(const SetupScreens&) = delete;
  SetupScreens(SetupScreens&&) = delete;
  SetupScreens& operator=(SetupScreens&&) = delete;
  ~SetupScreens();

  // Whether a setup screen is showing.
  bool isOpen() const;

  // Returns the error of a lookup that failed since the last call, for logging.
  std::optional<FetchError> takeError();

 private:
  class Screens;
  std::unique_ptr<Screens> screens_;
};
