#include "widgets.h"

#include <inter_fonts.h>

#include <algorithm>
#include <utility>
#include <vector>

#include "util/truncate.h"

namespace widgets {
namespace {
// The click handler may delete the object that was tapped, and itself with it: call a copy.
void onClick(lv_event_t* event) {
  const auto tapped = *static_cast<std::function<void()>*>(lv_event_get_user_data(event));
  tapped();
}

void onDelete(lv_event_t* event) {
  delete static_cast<std::function<void()>*>(lv_event_get_user_data(event));
}

void stroke(lv_obj_t* parent, const lv_point_precise_t* points, uint32_t count, lv_area_t at,
            uint32_t color) {
  lv_obj_t* line = lv_line_create(parent);
  lv_line_set_points(line, points, count);
  lv_obj_set_pos(line, at.x1, at.y1);
  lv_obj_set_style_line_width(line, 2, LV_PART_MAIN);
  lv_obj_set_style_line_rounded(line, true, LV_PART_MAIN);
  lv_obj_set_style_line_color(line, colorOf(color), LV_PART_MAIN);
}
}  // namespace

// The panel has 5, 6 and 5 bits and LVGL cuts the rest off, which turns the grey ground green.
// Round to the nearest colour the panel has.
lv_color_t colorOf(uint32_t hex) {
  const auto rounded = [hex](unsigned shift, uint32_t halfStep) {
    return static_cast<uint8_t>(std::min<uint32_t>(((hex >> shift) & 0xFF) + halfStep, 0xFF));
  };
  return lv_color_make(rounded(16, 4), rounded(8, 2), rounded(0, 4));
}

int32_t textWidth(const std::string& text, const lv_font_t* font) {
  lv_point_t size;
  lv_text_get_size(&size, text.c_str(), font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  return size.x;
}

lv_obj_t* label(lv_obj_t* parent, const Style& style, const std::string& text, int32_t x,
                int32_t baseline) {
  lv_obj_t* created = lv_label_create(parent);
  lv_label_set_text(created, text.c_str());
  lv_obj_set_style_text_font(created, style.font, LV_PART_MAIN);
  lv_obj_set_style_text_color(created, colorOf(style.color), LV_PART_MAIN);
  lv_obj_set_pos(created, x, baseline - (style.font->line_height - style.font->base_line));
  return created;
}

lv_obj_t* fittedLabel(lv_obj_t* parent, const Style& style, const std::string& text, Span span) {
  const auto width = [&style](const std::string& s) { return textWidth(s, style.font); };
  return label(parent, style, truncateToWidth(text, span.right - span.left, width), span.left,
               span.baseline);
}

lv_area_t areaOf(int32_t x, int32_t y, int32_t width, int32_t height) {
  return {x, y, x + width - 1, y + height - 1};
}

lv_obj_t* box(lv_obj_t* parent, const lv_area_t& area) {
  lv_obj_t* created = lv_obj_create(parent);
  lv_obj_set_pos(created, area.x1, area.y1);
  lv_obj_set_size(created, lv_area_get_width(&area), lv_area_get_height(&area));
  lv_obj_set_clickable(created, false);
  lv_obj_set_scrollable(created, false);
  return created;
}

void fill(lv_obj_t* object, uint32_t color) {
  lv_obj_set_style_bg_color(object, colorOf(color), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(object, LV_OPA_COVER, LV_PART_MAIN);
}

lv_obj_t* tappable(lv_obj_t* parent, const lv_area_t& area, std::function<void()> tapped) {
  lv_obj_t* created = box(parent, area);
  lv_obj_set_clickable(created, true);
  lv_obj_set_style_bg_color(created, colorOf(kPressed), LV_STATE_PRESSED);
  lv_obj_set_style_bg_opa(created, LV_OPA_COVER, LV_STATE_PRESSED);
  auto* handler = new std::function<void()>(std::move(tapped));
  lv_obj_add_event_cb(created, onClick, LV_EVENT_CLICKED, handler);
  lv_obj_add_event_cb(created, onDelete, LV_EVENT_DELETE, handler);
  return created;
}

lv_obj_t* scrollList(lv_obj_t* parent, const lv_area_t& area) {
  lv_obj_t* list = box(parent, area);
  lv_obj_set_scrollable(list, true);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  lv_obj_set_scroll_elastic(list, false);
  lv_obj_set_scroll_momentum(list, false);
  lv_obj_set_style_bg_color(list, colorOf(kDim), LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_opa(list, LV_OPA_COVER, LV_PART_SCROLLBAR);
  lv_obj_set_style_width(list, 4, LV_PART_SCROLLBAR);
  lv_obj_set_style_radius(list, 2, LV_PART_SCROLLBAR);
  lv_obj_set_style_pad_right(list, 4, LV_PART_SCROLLBAR);
  return list;
}

lv_obj_t* settingRow(lv_obj_t* list, int32_t index, std::function<void()> tapped) {
  lv_obj_t* row = tappable(list, areaOf(0, index * kSettingRowHeight, kWidth, kSettingRowHeight),
                           std::move(tapped));
  fill(box(row, areaOf(kTextLeft, 0, kTextRight - kTextLeft, 1)), kLine);
  return row;
}

void textButton(lv_obj_t* parent, const lv_point_t& at, const Style& style, const std::string& text,
                std::function<void()> tapped) {
  lv_obj_t* button = tappable(parent, areaOf(at.x, at.y, 120, 44), std::move(tapped));
  lv_obj_t* face = box(button, areaOf(0, 4, 120, 36));
  fill(face, kKey);
  lv_obj_set_style_radius(face, 6, LV_PART_MAIN);
  label(face, style, text, (120 - textWidth(text, style.font)) / 2, 25);
}

void backButton(lv_obj_t* parent, std::function<void()> back) {
  icon(tappable(parent, areaOf(0, 4, 48, 44), std::move(back)), Icon::Back, 12, 10, kDim);
}

void showCheck(lv_obj_t* mark, bool chosen) {
  lv_obj_clean(mark);
  lv_obj_set_style_radius(mark, 4, LV_PART_MAIN);
  lv_obj_set_style_border_width(mark, 2, LV_PART_MAIN);
  lv_obj_set_style_border_color(mark, colorOf(chosen ? kText : kDim), LV_PART_MAIN);
  fill(mark, chosen ? kText : kGround);
  // The border moves the children in by its width.
  if (chosen) icon(mark, Icon::Check, -2, -2, kGround);
}

void icon(lv_obj_t* parent, Icon which, int32_t x, int32_t y, uint32_t color) {
  // LVGL keeps a pointer to the points.
  static const lv_point_precise_t back[] = {{15, 5}, {8, 12}, {15, 19}};
  static const lv_point_precise_t check[] = {{6, 12}, {10, 16}, {18, 8}};
  static const lv_point_precise_t slash[] = {{7, 7}, {17, 17}};
  static const lv_point_precise_t backslash[] = {{17, 7}, {7, 17}};
  static const lv_point_precise_t outline[] = {{9, 6}, {20, 6}, {20, 18}, {9, 18}, {3, 12}, {9, 6}};
  static const lv_point_precise_t crossDown[] = {{12, 9}, {17, 14}};
  static const lv_point_precise_t crossUp[] = {{17, 9}, {12, 14}};
  const lv_area_t at = areaOf(x, y, 24, 24);
  switch (which) {
    case Icon::Back:
      stroke(parent, back, 3, at, color);
      break;
    case Icon::Check:
      stroke(parent, check, 3, at, color);
      break;
    case Icon::Clear:
      stroke(parent, slash, 2, at, color);
      stroke(parent, backslash, 2, at, color);
      break;
    case Icon::Delete:
      stroke(parent, outline, 6, at, color);
      stroke(parent, crossDown, 2, at, color);
      stroke(parent, crossUp, 2, at, color);
      break;
  }
}

}  // namespace widgets
