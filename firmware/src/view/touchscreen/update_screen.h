#pragma once

#include <lvgl.h>

#include <functional>

#include "update/updater.h"

// The installed version, the button that checks for a newer one, and what came of it.
class UpdateScreen {
 public:
  // Draws onto page, which the caller empties when the screen is left.
  UpdateScreen(lv_obj_t* page, Updater& updater, std::function<void()> back);

  // Follows what the updater is doing; call a few times a second.
  void tick();

 private:
  void show();

  Updater& updater_;
  lv_obj_t* body_;
  UpdateState shown_;
};
