#pragma once

#include <lvgl.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "provider/setup_lookups.h"
#include "util/job_runner.h"

// The screen on which the owner types a Station's name and picks one of those found.
class StationScreen {
 public:
  struct Actions {
    std::function<void()> back;
    // Saves the Station and leaves the screen; false if it could not be saved.
    std::function<bool(const Station&)> pick;
    // A search failed, wanted or not. Called even after the screen was left.
    std::function<void(const FetchError&)> failed;
  };

  // Draws onto page, which the caller empties when the screen is left.
  StationScreen(lv_obj_t* page, SetupLookups& lookups, JobRunner& runner, Actions actions);
  StationScreen(const StationScreen&) = delete;
  StationScreen& operator=(const StationScreen&) = delete;
  StationScreen(StationScreen&&) = delete;
  StationScreen& operator=(StationScreen&&) = delete;
  // The answers still under way are no longer wanted.
  ~StationScreen() { ++*wanted_; }

  // Searches once the typing has paused; call a few times a second.
  void tick();

 private:
  void typed(const std::string& key);
  void changed();
  void search();
  void found(const StationSearchResult& result);
  void showField();
  void showMessage(const std::string& message, uint32_t color);
  void showStations(const std::string& message);
  void pick(size_t index);

  SetupLookups& lookups_;
  JobRunner& runner_;
  Actions actions_;
  lv_obj_t* field_;
  lv_obj_t* list_;
  std::string text_;
  std::string query_;  // the text as last looked at, without spaces around it
  std::vector<Station> stations_;
  bool waiting_ = false;  // for a pause in the typing
  uint32_t changedAt_ = 0;
  // Counts up with every change; shared with the jobs, which may outlive the screen.
  std::shared_ptr<std::atomic<unsigned>> wanted_ = std::make_shared<std::atomic<unsigned>>(0);
};
