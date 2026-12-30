#include "simulator/memory_screen.h"

#include <lvgl.h>

#include <cstdio>

namespace {
constexpr int32_t kWidth = 480;
constexpr int32_t kHeight = 320;

void flushDone(lv_display_t* display, const lv_area_t* /*area*/, uint8_t* /*pixels*/) {
  lv_display_flush_ready(display);
}
}  // namespace

MemoryScreen::MemoryScreen() : frame_(static_cast<size_t>(kWidth) * kHeight) {
  lv_init();
  lv_display_t* display = lv_display_create(kWidth, kHeight);
  lv_display_set_buffers(display, frame_.data(), nullptr,
                         static_cast<uint32_t>(frame_.size() * sizeof(uint16_t)),
                         LV_DISPLAY_RENDER_MODE_DIRECT);
  lv_display_set_flush_cb(display, flushDone);
}

MemoryScreen::~MemoryScreen() { lv_deinit(); }

std::vector<std::string> MemoryScreen::texts() {
  const lv_obj_t* screen = lv_screen_active();
  std::vector<std::string> texts;
  for (uint32_t i = 0; i < lv_obj_get_child_count(screen); i++) {
    lv_obj_t* child = lv_obj_get_child(screen, static_cast<int32_t>(i));
    if (lv_obj_check_type(child, &lv_label_class)) texts.emplace_back(lv_label_get_text(child));
  }
  return texts;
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
