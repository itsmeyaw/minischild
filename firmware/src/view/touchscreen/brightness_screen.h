#pragma once

#include <lvgl.h>

#include <functional>

#include "settings/settings.h"

// The brightness by day and during Night Hours, each in the steps of kBacklightLevels.
class BrightnessScreen {
 public:
  struct Actions {
    std::function<void()> back;
    std::function<void(int percent)> preview;  // the screen is to show this level
    // False if it could not be saved.
    std::function<bool(const DisplaySettings&)> save;
  };

  BrightnessScreen(lv_obj_t* page, const DisplaySettings& saved, Actions actions);

 private:
  struct Level {
    int* percent;  // in chosen_
    lv_obj_t* steps;
  };

  void addLevel(const Level& level, const char* name, int32_t top);
  void showSteps(const Level& level, const char* name);
  void save();

  Actions actions_;
  DisplaySettings chosen_;
  lv_obj_t* hint_;
};
