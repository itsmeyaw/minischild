#pragma once

#include <lvgl.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "board/board_selection.h"
#include "choice_list.h"
#include "provider/setup_lookups.h"
#include "util/job_runner.h"

// The screen on which the owner chooses which of the Station's Platforms to show.
class PlatformsScreen {
 public:
  struct Actions {
    std::function<void()> back;
    // Saves the chosen Platforms and leaves the screen; false if they could not be saved.
    std::function<bool(const std::vector<std::string>&)> save;
    // The lookup failed, wanted or not. Called even after the screen was left.
    std::function<void(const FetchError&)> failed;
  };

  // Draws onto page, which the caller empties when the screen is left.
  PlatformsScreen(lv_obj_t* page, SetupLookups& lookups, JobRunner& runner, BoardSelection saved,
                  Actions actions);
  PlatformsScreen(const PlatformsScreen&) = delete;
  PlatformsScreen& operator=(const PlatformsScreen&) = delete;
  PlatformsScreen(PlatformsScreen&&) = delete;
  PlatformsScreen& operator=(PlatformsScreen&&) = delete;
  ~PlatformsScreen() = default;

 private:
  void found(const StationPlatforms& due);
  int32_t explain(bool someWithout);
  void addRow(const std::string& name, bool due, int32_t top);
  bool store(const std::vector<bool>& chosen);

  BoardSelection saved_;
  std::function<bool(const std::vector<std::string>&)> save_;
  ChoiceList choices_;
  std::vector<std::string> listed_;
};
