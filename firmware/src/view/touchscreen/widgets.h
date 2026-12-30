#pragma once

#include <lvgl.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

// What the touchscreen's screens are drawn with, in the colours of design A,
// docs/design/departure-board.html.
namespace widgets {

constexpr int32_t kWidth = 480;
constexpr int32_t kHeight = 320;
constexpr int32_t kMargin = 16;
// Where the text of a setup screen's rows starts and ends.
constexpr int32_t kTextLeft = 60;
constexpr int32_t kTextRight = kWidth - kMargin;

constexpr uint32_t kGround = 0x17181a;
constexpr uint32_t kText = 0xc3c6ca;
constexpr uint32_t kDim = 0x8f9398;
constexpr uint32_t kLine = 0x292b2e;
constexpr uint32_t kWarn = 0xcfa35f;
constexpr uint32_t kKey = 0x25272a;
constexpr uint32_t kPressed = 0x3a3d41;  // under the finger

struct Style {
  const lv_font_t* font;
  uint32_t color;
};

// The colour as the panel can show it.
lv_color_t colorOf(uint32_t hex);

int32_t textWidth(const std::string& text, const lv_font_t* font);

// One line of text starting at x, standing on the baseline.
lv_obj_t* label(lv_obj_t* parent, const Style& style, const std::string& text, int32_t x,
                int32_t baseline);

// Where a line of text may stand.
struct Span {
  int32_t left;
  int32_t right;
  int32_t baseline;
};

// The same, shortened with "…" to fit.
lv_obj_t* fittedLabel(lv_obj_t* parent, const Style& style, const std::string& text, Span span);

// A rectangle that does not react to touches. Without a fill it only holds other things.
lv_obj_t* box(lv_obj_t* parent, const lv_area_t& area);
void fill(lv_obj_t* object, uint32_t color);

// A box that calls tapped, and shows that a finger is on it.
lv_obj_t* tappable(lv_obj_t* parent, const lv_area_t& area, std::function<void()> tapped);

// A list of rows below each other that scrolls with the finger, without gliding on.
lv_obj_t* scrollList(lv_obj_t* parent, const lv_area_t& area);

constexpr int32_t kSettingRowHeight = 52;
constexpr int32_t kSettingRowBaseline = 33;

// The index-th row of a list of settings or networks, with a line above it.
lv_obj_t* settingRow(lv_obj_t* list, int32_t index, std::function<void()> tapped);

// A button of 120x44 with a word on it, its top left corner at x, y.
void textButton(lv_obj_t* parent, const lv_point_t& at, const Style& style, const std::string& text,
                std::function<void()> tapped);

// The arrow back, at the top left of a setup screen.
void backButton(lv_obj_t* parent, std::function<void()> back);

constexpr int32_t kCheckSize = 24;

// Fills a box of kCheckSize square to show whether its row is chosen.
void showCheck(lv_obj_t* mark, bool chosen);

// An area given by its top left corner and size.
lv_area_t areaOf(int32_t x, int32_t y, int32_t width, int32_t height);

// The line icons of the design, on their 24x24 grid with its top left corner at x, y.
enum class Icon { Back, Check, Clear, Delete };
void icon(lv_obj_t* parent, Icon which, int32_t x, int32_t y, uint32_t color);

}  // namespace widgets
