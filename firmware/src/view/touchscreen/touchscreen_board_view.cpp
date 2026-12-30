#include "view/touchscreen/touchscreen_board_view.h"

#include <inter_fonts.h>
#include <lvgl.h>

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <string>
#include <utility>

#include "view/countdown.h"
#include "widgets.h"

namespace {
using namespace widgets;

// What the board is drawn with: by day, and at night as design A has it.
struct Palette {
  uint32_t ground;
  uint32_t text;
  uint32_t dim;
  uint32_t line;
  uint32_t warn;
};
constexpr Palette kByDay{kGround, kText, kDim, kLine, kWarn};
constexpr Palette kAtNight{0x09090a, 0x8c8984, 0x7d7a76, 0x1a1a1b, 0x9a7a48};

// What holds for every row of one board.
struct Look {
  const Palette& colors;
  bool old;  // clock times instead of minutes
};

// Sizes of design A, docs/design/departure-board.html.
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

// Draws one line of text starting at x, standing on the baseline.
lv_obj_t* draw(const Style& style, const std::string& text, int32_t x, int32_t baseline) {
  return label(lv_screen_active(), style, text, x, baseline);
}

// Draws text that ends at right, and returns where it starts.
int32_t drawEndingAt(const Style& style, const std::string& text, int32_t right, int32_t baseline) {
  const int32_t x = right - textWidth(text, style.font);
  draw(style, text, x, baseline);
  return x;
}

lv_obj_t* drawFitted(const Style& style, const std::string& text, int32_t x, int32_t right,
                     int32_t baseline) {
  return fittedLabel(lv_screen_active(), style, text, {x, right, baseline});
}

void drawSeparator(const Palette& colors, int32_t y) {
  lv_obj_t* line = lv_obj_create(lv_screen_active());
  lv_obj_set_pos(line, kMargin, y);
  lv_obj_set_size(line, kRight - kMargin, 1);
  lv_obj_set_style_bg_color(line, colorOf(colors.line), LV_PART_MAIN);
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

void clearScreen(const Palette& colors) {
  lv_obj_t* screen = lv_screen_active();
  lv_obj_clean(screen);
  lv_obj_set_style_bg_color(screen, colorOf(colors.ground), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
}

void startScreen(const Palette& colors, const std::string& station, time_t now) {
  clearScreen(colors);
  const int32_t clock = drawEndingAt({&inter_semibold_20, colors.text}, timeText(now, "%H:%M"),
                                     kRight, kHeaderBaseline);
  const int32_t date = drawEndingAt({&inter_regular_20, colors.dim}, dateText(now),
                                    clock - kClockGap, kHeaderBaseline);
  if (!station.empty()) {
    drawFitted({&inter_regular_20, colors.dim}, station, kMargin, date - kGap, kHeaderBaseline);
  }
}

// The minutes, or the clock time when the data is old. Returns where it starts.
int32_t drawDue(const Look& look, const Departure& d, time_t now, int32_t baseline) {
  const auto& [colors, old] = look;
  const Style big{&inter_semibold_24, colors.text};
  if (old) return drawEndingAt(big, timeText(departureTime(d), "%H:%M"), kRight, baseline);
  std::string value = countdownLabel(d, now);
  if (value == "now") return drawEndingAt(big, value, kRight, baseline);
  value.resize(value.find(' '));
  const int32_t unit = drawEndingAt({&inter_regular_16, colors.dim}, "min", kRight, baseline);
  return drawEndingAt(big, value, unit - kUnitGap, baseline);
}

// Draws what stands right of the Headsign, and returns where it starts.
int32_t drawStatus(const Look& look, const Departure& d, time_t now, int32_t baseline) {
  const auto& [colors, old] = look;
  if (d.scheduleRelationship == ScheduleRelationship::Skipped) {
    const Style dim{&inter_regular_20, colors.dim};
    const int32_t word = drawEndingAt(dim, "Canceled", kRight, baseline);
    const int32_t time = word - kGap;
    const std::string scheduled = timeText(d.scheduledDepartureTime, "%H:%M");
    const int32_t x = time - textWidth(scheduled, dim.font);
    lv_obj_set_style_text_decor(draw(dim, scheduled, x, baseline), LV_TEXT_DECOR_STRIKETHROUGH,
                                LV_PART_MAIN);
    return x;
  }
  const int32_t due = drawDue(look, d, now, baseline);
  const int minutes = d.departure ? d.departure->delay / 60 : 0;
  if (minutes == 0) return due;
  const std::string delay = (minutes > 0 ? "+" : "\u2212") + std::to_string(std::abs(minutes));
  return drawEndingAt({&inter_regular_20, old ? colors.dim : colors.warn}, delay, due - kGap,
                      baseline);
}

void drawRow(const Look& look, const Departure& d, time_t now, int32_t top) {
  const auto& [colors, old] = look;
  drawSeparator(colors, top);
  const bool skipped = d.scheduleRelationship == ScheduleRelationship::Skipped;
  const int32_t baseline = top + (old ? kOldRowBaseline : kRowBaseline);
  const Style route{skipped ? &inter_regular_22 : &inter_semibold_22,
                    skipped ? colors.dim : colors.text};
  const lv_obj_t* name =
      drawFitted(route, d.routeShortName, kMargin, kMargin + kMaxRouteWidth, baseline);
  // A long Route name pushes its Headsign along instead of running into it.
  const int32_t headsign = std::max(
      kMargin + kRouteWidth, kMargin + textWidth(lv_label_get_text(name), route.font) + kRouteGap);
  const int32_t status = drawStatus(look, d, now, baseline);
  lv_obj_t* label = drawFitted({&inter_regular_22, route.color}, d.tripHeadsign, headsign,
                               status - kGap, baseline);
  if (skipped) {
    lv_obj_set_style_text_decor(label, LV_TEXT_DECOR_STRIKETHROUGH, LV_PART_MAIN);
  }
}

std::string emptyText(const DepartureBoard& board) {
  return board.hiddenByPlatforms ? "No upcoming departures on your Platforms"
                                 : "No upcoming departures";
}

// The one sentence shown instead of, or under, the list.
void drawSentence(const std::string& text, uint32_t color, int32_t baseline) {
  draw({&inter_regular_20, color}, text, kMargin, baseline);
}
}  // namespace

void TouchscreenBoardView::setNight(bool night) {
  if (night == night_) return;
  night_ = night;
  if (draw_) draw_();
}

void TouchscreenBoardView::show(std::function<void()> draw) {
  draw_ = std::move(draw);
  draw_();
}

void TouchscreenBoardView::render(const DepartureBoard& board, time_t now,
                                  std::optional<time_t> staleSince) {
  // MVV's Departures can use more than one name for a Station.
  if (stationName_.empty()) stationName_ = board.stopName;
  show([this, board = board, station = stationName_, now, staleSince, shown = rows()] {
    const Palette& colors = night_ ? kAtNight : kByDay;
    const bool old = staleSince.has_value();
    startScreen(colors, station, now);
    int32_t top = kListTop;
    for (size_t i = 0; i < board.departures.size() && i < shown; i++) {
      drawRow({colors, old}, board.departures[i], now, top);
      top += old ? kOldRowHeight : kRowHeight;
    }
    if (board.departures.empty()) {
      drawSentence(emptyText(board), colors.dim, kListTop + kRowBaseline);
    }
    if (old) {
      drawSeparator(colors, kNoticeTop);
      drawSentence("No connection, last updated " + timeText(*staleSince, "%H:%M"), colors.warn,
                   kNoticeBaseline);
    }
  });
}

void TouchscreenBoardView::renderStarting() {
  show([this] {
    const Palette& colors = night_ ? kAtNight : kByDay;
    clearScreen(colors);
    drawSentence("Connecting", colors.dim, kListTop + kRowBaseline);
  });
}

void TouchscreenBoardView::renderLoading(time_t now) {
  show([this, now] {
    const Palette& colors = night_ ? kAtNight : kByDay;
    startScreen(colors, stationName_, now);
    drawSentence("Loading departures", colors.dim, kListTop + kRowBaseline);
  });
}

void TouchscreenBoardView::renderNoConnection(time_t now) {
  show([this, now] {
    const Palette& colors = night_ ? kAtNight : kByDay;
    startScreen(colors, stationName_, now);
    drawSentence("No connection, still trying", colors.dim, kListTop + kRowBaseline);
  });
}
