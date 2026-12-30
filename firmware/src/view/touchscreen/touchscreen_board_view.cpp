#include "view/touchscreen/touchscreen_board_view.h"

#include <inter_fonts.h>
#include <lvgl.h>

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <string>

#include "util/truncate.h"
#include "view/countdown.h"

namespace {
// Sizes and colours of design A, docs/design/departure-board.html.
constexpr int32_t kMargin = 16;
constexpr int32_t kRight = 480 - kMargin;
constexpr int32_t kHeaderBaseline = 29;
constexpr int32_t kListTop = 44;
constexpr int32_t kRowHeight = 45;
constexpr int32_t kRowBaseline = 31;
// Old data: shorter rows leave room for the line under the list.
constexpr int32_t kOldRowHeight = 39;
constexpr int32_t kOldRowBaseline = 28;
constexpr int32_t kNoticeTop = kListTop + 6 * kOldRowHeight;
constexpr int32_t kNoticeBaseline = kNoticeTop + 28;
constexpr int32_t kRouteWidth = 52;
constexpr int32_t kMaxRouteWidth = 160;  // a longer Route name is shortened
constexpr int32_t kGap = 12;       // before the minutes, and before whatever follows a Headsign
constexpr int32_t kRouteGap = 8;   // narrow enough that three digits stay in the column
constexpr int32_t kUnitGap = 5;    // between the number and "min"
constexpr int32_t kClockGap = 16;  // between the date and the time in the header

constexpr uint32_t kGround = 0x17181a;
constexpr uint32_t kText = 0xc3c6ca;
constexpr uint32_t kDim = 0x8f9398;
constexpr uint32_t kLine = 0x292b2e;
constexpr uint32_t kWarn = 0xcfa35f;

struct Style {
  const lv_font_t* font;
  uint32_t color;
};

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

// Draws one line of text starting at x, standing on the baseline.
lv_obj_t* draw(const Style& style, const std::string& text, int32_t x, int32_t baseline) {
  lv_obj_t* label = lv_label_create(lv_screen_active());
  lv_label_set_text(label, text.c_str());
  lv_obj_set_style_text_font(label, style.font, LV_PART_MAIN);
  lv_obj_set_style_text_color(label, colorOf(style.color), LV_PART_MAIN);
  lv_obj_set_pos(label, x, baseline - (style.font->line_height - style.font->base_line));
  return label;
}

// Draws text that ends at right, and returns where it starts.
int32_t drawEndingAt(const Style& style, const std::string& text, int32_t right, int32_t baseline) {
  const int32_t x = right - textWidth(text, style.font);
  draw(style, text, x, baseline);
  return x;
}

lv_obj_t* drawFitted(const Style& style, const std::string& text, int32_t x, int32_t right,
                     int32_t baseline) {
  const auto width = [&style](const std::string& s) { return textWidth(s, style.font); };
  return draw(style, truncateToWidth(text, right - x, width), x, baseline);
}

void drawSeparator(int32_t y) {
  lv_obj_t* line = lv_obj_create(lv_screen_active());
  lv_obj_set_pos(line, kMargin, y);
  lv_obj_set_size(line, kRight - kMargin, 1);
  lv_obj_set_style_bg_color(line, colorOf(kLine), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(line, LV_OPA_COVER, LV_PART_MAIN);
}

std::string timeText(time_t t, const char* format) {
  std::tm local{};
  localtime_r(&t, &local);
  char text[16];
  std::strftime(text, sizeof(text), format, &local);
  return text;
}

// "Tue 29 Dec": strftime has no portable day without a leading zero.
std::string dateText(time_t t) {
  std::tm local{};
  localtime_r(&t, &local);
  return timeText(t, "%a ") + std::to_string(local.tm_mday) + timeText(t, " %b");
}

void clearScreen() {
  lv_obj_t* screen = lv_screen_active();
  lv_obj_clean(screen);
  lv_obj_set_style_bg_color(screen, colorOf(kGround), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
}

void startScreen(const std::string& station, time_t now) {
  clearScreen();
  const int32_t clock =
      drawEndingAt({&inter_semibold_20, kText}, timeText(now, "%H:%M"), kRight, kHeaderBaseline);
  const int32_t date =
      drawEndingAt({&inter_regular_20, kDim}, dateText(now), clock - kClockGap, kHeaderBaseline);
  if (!station.empty()) {
    drawFitted({&inter_regular_20, kDim}, station, kMargin, date - kGap, kHeaderBaseline);
  }
}

// The minutes, or the clock time when the data is old. Returns where it starts.
int32_t drawDue(const Departure& d, time_t now, bool old, int32_t baseline) {
  const Style big{&inter_semibold_24, kText};
  if (old) return drawEndingAt(big, timeText(departureTime(d), "%H:%M"), kRight, baseline);
  std::string value = countdownLabel(d, now);
  if (value == "now") return drawEndingAt(big, value, kRight, baseline);
  value.resize(value.find(' '));
  const int32_t unit = drawEndingAt({&inter_regular_16, kDim}, "min", kRight, baseline);
  return drawEndingAt(big, value, unit - kUnitGap, baseline);
}

// Draws what stands right of the Headsign, and returns where it starts.
int32_t drawStatus(const Departure& d, time_t now, bool old, int32_t baseline) {
  if (d.scheduleRelationship == ScheduleRelationship::Skipped) {
    const Style dim{&inter_regular_20, kDim};
    const int32_t word = drawEndingAt(dim, "Canceled", kRight, baseline);
    const int32_t time = word - kGap;
    const std::string scheduled = timeText(d.scheduledDepartureTime, "%H:%M");
    const int32_t x = time - textWidth(scheduled, dim.font);
    lv_obj_set_style_text_decor(draw(dim, scheduled, x, baseline), LV_TEXT_DECOR_STRIKETHROUGH,
                                LV_PART_MAIN);
    return x;
  }
  const int32_t due = drawDue(d, now, old, baseline);
  const int minutes = d.departure ? d.departure->delay / 60 : 0;
  if (minutes == 0) return due;
  const std::string delay = (minutes > 0 ? "+" : "\u2212") + std::to_string(std::abs(minutes));
  return drawEndingAt({&inter_regular_20, old ? kDim : kWarn}, delay, due - kGap, baseline);
}

void drawRow(const Departure& d, time_t now, bool old, int32_t top) {
  drawSeparator(top);
  const bool skipped = d.scheduleRelationship == ScheduleRelationship::Skipped;
  const int32_t baseline = top + (old ? kOldRowBaseline : kRowBaseline);
  const Style route{skipped ? &inter_regular_22 : &inter_semibold_22, skipped ? kDim : kText};
  const lv_obj_t* name =
      drawFitted(route, d.routeShortName, kMargin, kMargin + kMaxRouteWidth, baseline);
  // A long Route name pushes its Headsign along instead of running into it.
  const int32_t headsign = std::max(
      kMargin + kRouteWidth, kMargin + textWidth(lv_label_get_text(name), route.font) + kRouteGap);
  const int32_t status = drawStatus(d, now, old, baseline);
  lv_obj_t* label = drawFitted({&inter_regular_22, route.color}, d.tripHeadsign, headsign,
                               status - kGap, baseline);
  if (skipped) {
    lv_obj_set_style_text_decor(label, LV_TEXT_DECOR_STRIKETHROUGH, LV_PART_MAIN);
  }
}

// The one sentence shown instead of, or under, the list.
void drawSentence(const std::string& text, uint32_t color, int32_t baseline) {
  draw({&inter_regular_20, color}, text, kMargin, baseline);
}
}  // namespace

void TouchscreenBoardView::render(const DepartureBoard& board, time_t now,
                                  std::optional<time_t> staleSince, Refresh /*refresh*/) {
  const bool old = staleSince.has_value();
  startScreen(board.stopName, now);
  int32_t top = kListTop;
  for (size_t i = 0; i < board.departures.size() && i < rows(); i++) {
    drawRow(board.departures[i], now, old, top);
    top += old ? kOldRowHeight : kRowHeight;
  }
  if (board.departures.empty()) {
    drawSentence("No upcoming departures", kDim, kListTop + kRowBaseline);
  }
  if (old) {
    drawSeparator(kNoticeTop);
    drawSentence("No connection, last updated " + timeText(*staleSince, "%H:%M"), kWarn,
                 kNoticeBaseline);
  }
}

void TouchscreenBoardView::renderStarting() {
  clearScreen();
  drawSentence("Connecting", kDim, kListTop + kRowBaseline);
}

void TouchscreenBoardView::renderLoading(time_t now, Refresh /*refresh*/) {
  startScreen("", now);
  drawSentence("Loading departures", kDim, kListTop + kRowBaseline);
}

void TouchscreenBoardView::renderNoConnection(time_t now, Refresh /*refresh*/) {
  startScreen("", now);
  drawSentence("No connection, still trying", kDim, kListTop + kRowBaseline);
}
