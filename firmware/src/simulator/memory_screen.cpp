#include "simulator/memory_screen.h"

#include <lvgl.h>

#include <algorithm>
#include <cstdio>
#include <functional>
#include <string>

namespace {
constexpr int32_t kWidth = 480;
constexpr int32_t kHeight = 320;

void flushDone(lv_display_t* display, const lv_area_t* /*area*/, uint8_t* /*pixels*/) {
  lv_display_flush_ready(display);
}

// Visits everything drawn below parent that shows at least in part, in drawing order.
void forEachVisible(lv_obj_t* parent, const std::function<void(lv_obj_t*)>& visit) {
  lv_obj_update_layout(parent);
  std::vector<lv_obj_t*> next{parent};
  while (!next.empty()) {
    lv_obj_t* object = next.back();
    next.pop_back();
    if (object != parent) {
      if (!lv_obj_is_visible(object)) continue;
      visit(object);
    }
    // Last child first onto the stack, so that the first is visited first.
    for (uint32_t i = lv_obj_get_child_count(object); i > 0; i--) {
      next.push_back(lv_obj_get_child(object, static_cast<int32_t>(i - 1)));
    }
  }
}

bool coversScreen(const lv_obj_t* object) {
  return lv_obj_get_width(object) == kWidth && lv_obj_get_height(object) == kHeight &&
         lv_obj_get_style_bg_opa(object, LV_PART_MAIN) == LV_OPA_COVER;
}

int keyRows(const lv_obj_t* matrix) {
  int rows = 1;
  for (const char* const* key = lv_buttonmatrix_get_map(matrix); **key != '\0'; key++) {
    if (std::string(*key) == "\n") rows++;
  }
  return rows;
}
}  // namespace

MemoryScreen::MemoryScreen() : frame_(static_cast<size_t>(kWidth) * kHeight) {
  lv_init();
  lv_display_t* display = lv_display_create(kWidth, kHeight);
  lv_display_set_buffers(display, frame_.data(), nullptr,
                         static_cast<uint32_t>(frame_.size() * sizeof(uint16_t)),
                         LV_DISPLAY_RENDER_MODE_DIRECT);
  lv_display_set_flush_cb(display, flushDone);
  lv_test_indev_create_all();
}

MemoryScreen::~MemoryScreen() { lv_deinit(); }

std::vector<std::string> MemoryScreen::texts() {
  std::vector<std::string> texts;
  forEachVisible(lv_screen_active(), [&texts](lv_obj_t* object) {
    if (lv_obj_check_type(object, &lv_label_class)) texts.emplace_back(lv_label_get_text(object));
  });
  forEachVisible(lv_layer_top(), [&texts](lv_obj_t* object) {
    // What covers the whole screen hides everything drawn before it.
    if (coversScreen(object)) texts.clear();
    if (lv_obj_check_type(object, &lv_label_class)) texts.emplace_back(lv_label_get_text(object));
  });
  return texts;
}

void MemoryScreen::tap(int x, int y) { lv_test_mouse_click_at(x, y); }

void MemoryScreen::drag(int x, int fromY, int toY) {
  lv_test_mouse_move_to(x, fromY);
  lv_test_mouse_press();
  lv_test_wait(50);
  for (int step = 1; step <= 10; step++) {
    lv_test_mouse_move_to(x, fromY + (toY - fromY) * step / 10);
    lv_test_wait(30);
  }
  lv_test_mouse_release();
  lv_test_wait(100);
}

void MemoryScreen::wait(uint32_t ms) { lv_test_wait(ms); }

int MemoryScreen::smallestTouchHeight() {
  int smallest = kHeight;
  const auto measure = [&smallest](lv_obj_t* object) {
    if (!lv_obj_is_clickable(object)) return;
    int height = lv_obj_get_height(object);
    // A keyboard is one object; what a finger hits is one of its rows of keys.
    if (lv_obj_check_type(object, &lv_buttonmatrix_class)) height /= keyRows(object);
    smallest = std::min(smallest, height);
  };
  // The board on the screen below has no touch areas: the top layer covers all of it.
  forEachVisible(lv_layer_top(), measure);
  return smallest;
}

bool MemoryScreen::matches(const std::string& reference) {
  if (lv_test_screenshot_compare(reference.c_str()) == LV_TEST_SCREENSHOT_RESULT_PASSED) {
    return true;
  }
  // LVGL puts <name>_err.png beside the reference; move it out of the repo.
  const std::string stem = reference.substr(0, reference.rfind('.'));
  const std::string name = stem.substr(stem.rfind('/') + 1);
  const std::string actual = ".pio/" + name + "_actual.png";
  if (std::rename(("test/" + stem + "_err.png").c_str(), actual.c_str()) == 0) {
    std::printf("Drawn image: %s\n", actual.c_str());
  }
  return false;
}
