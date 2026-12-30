#pragma once

#include <lvgl.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "board/board_selection.h"
#include "provider/setup_lookups.h"
#include "util/job_runner.h"

// The screen on which the owner chooses which of the Station's Route Directions to show.
class RouteDirectionsScreen {
 public:
  struct Actions {
    std::function<void()> back;
    // Saves the chosen IDs and leaves the screen; false if they could not be saved.
    std::function<bool(const std::vector<std::string>&)> save;
    // The lookup failed, wanted or not. Called even after the screen was left.
    std::function<void(const FetchError&)> failed;
  };

  // Draws onto page, which the caller empties when the screen is left.
  RouteDirectionsScreen(lv_obj_t* page, SetupLookups& lookups, JobRunner& runner,
                        BoardSelection saved, Actions actions);
  RouteDirectionsScreen(const RouteDirectionsScreen&) = delete;
  RouteDirectionsScreen& operator=(const RouteDirectionsScreen&) = delete;
  RouteDirectionsScreen(RouteDirectionsScreen&&) = delete;
  RouteDirectionsScreen& operator=(RouteDirectionsScreen&&) = delete;
  // An answer still under way is no longer wanted.
  ~RouteDirectionsScreen() { *open_ = false; }

 private:
  void load();
  void found(const RouteDirectionListResult& result);
  void showList();
  int32_t showGone();
  void addRow(size_t index, int32_t top);
  void showStatus(const std::string& message, uint32_t color);
  void showChoice();
  void toggle(size_t index);
  void save();

  SetupLookups& lookups_;
  JobRunner& runner_;
  BoardSelection saved_;
  Actions actions_;
  lv_obj_t* button_;  // Save or Retry
  lv_obj_t* status_;  // above the list: what the choice means, or why there is no list
  lv_obj_t* list_;
  std::vector<RouteDirection> listed_;
  std::vector<bool> chosen_;      // by the index in listed_
  std::vector<lv_obj_t*> marks_;  // the same
  // Shared with the job, which may outlive the screen.
  std::shared_ptr<std::atomic<bool>> open_ = std::make_shared<std::atomic<bool>>(true);
};
