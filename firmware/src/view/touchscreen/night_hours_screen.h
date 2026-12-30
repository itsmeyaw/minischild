#pragma once

#include <lvgl.h>

#include <functional>

#include "settings/settings.h"

// Whether Night Hours are on, and when they start and end.
class NightHoursScreen {
 public:
  struct Actions {
    std::function<void()> back;
    // False if it could not be saved.
    std::function<bool(const NightHours&)> save;
  };

  NightHoursScreen(lv_obj_t* page, const NightHours& saved, Actions actions);

 private:
  void showRows();
  void addTime(int& time, int other, const char* name, int32_t top);
  void save();

  Actions actions_;
  NightHours chosen_;
  lv_obj_t* rows_;
  lv_obj_t* hint_ = nullptr;  // the line under the rows
};
