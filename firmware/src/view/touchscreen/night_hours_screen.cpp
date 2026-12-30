#include "night_hours_screen.h"

#include <inter_fonts.h>

#include <utility>

#include "widgets.h"

namespace {
using namespace widgets;

constexpr int32_t kRowsTop = 52;
constexpr int32_t kStep = 30;  // minutes
constexpr int32_t kDayLength = 24 * 60;
constexpr int32_t kButtonWidth = 48;
constexpr int32_t kTimeWidth = 80;
constexpr int32_t kLaterLeft = kTextRight - kButtonWidth;
constexpr int32_t kTimeLeft = kLaterLeft - kTimeWidth;
constexpr int32_t kEarlierLeft = kTimeLeft - kButtonWidth;
constexpr int32_t kHintBaseline = 3 * kSettingRowHeight + 36;

// A key with a sign, for one step of a time.
void stepButton(lv_obj_t* row, int32_t left, const char* sign, std::function<void()> tapped) {
  lv_obj_t* button = tappable(row, areaOf(left, 4, kButtonWidth, 44), std::move(tapped));
  lv_obj_t* face = box(button, areaOf(2, 4, kButtonWidth - 4, 36));
  fill(face, kKey);
  lv_obj_set_style_radius(face, 5, LV_PART_MAIN);
  label(face, {&inter_regular_22, kText}, sign,
        (kButtonWidth - 4 - textWidth(sign, &inter_regular_22)) / 2, 26);
}

// The time a step leads to. It never lands on the other one: equal times could mean all day or
// never.
int stepped(int time, int step, int other) {
  const int next = (time + step + kDayLength) % kDayLength;
  return next == other ? (next + step + kDayLength) % kDayLength : next;
}
}  // namespace

NightHoursScreen::NightHoursScreen(lv_obj_t* page, const NightHours& saved, Actions actions)
    : actions_(std::move(actions)),
      chosen_(saved),
      rows_(box(page, areaOf(0, kRowsTop, kWidth, kHeight - kRowsTop))) {
  backButton(page, actions_.back);
  label(page, {&inter_semibold_22, kText}, "Night Hours", kTextLeft, 34);
  textButton(page, {kTextRight - 120, 4}, {&inter_regular_20, kText}, "Save", [this] { save(); });
  showRows();
}

void NightHoursScreen::showRows() {
  lv_obj_clean(rows_);
  lv_obj_t* row = settingRow(rows_, 0, [this] {
    chosen_.on = !chosen_.on;
    showRows();
  });
  label(row, {&inter_regular_22, kText}, "Dim at night", kTextLeft, kSettingRowBaseline);
  const char* state = chosen_.on ? "On" : "Off";
  label(row, {&inter_regular_20, kDim}, state, kTextRight - textWidth(state, &inter_regular_20),
        kSettingRowBaseline);
  if (chosen_.on) {
    addTime(chosen_.start, chosen_.end, "Start", kSettingRowHeight);
    addTime(chosen_.end, chosen_.start, "End", 2 * kSettingRowHeight);
  }
  hint_ = label(rows_, {&inter_regular_20, kDim},
                chosen_.on ? "A touch brightens the screen for 30 seconds."
                           : "The screen stays at the day level all night.",
                kMargin, kHintBaseline);
}

// A row with the time between a button for earlier and one for later.
void NightHoursScreen::addTime(int& time, int other, const char* name, int32_t top) {
  lv_obj_t* row = box(rows_, areaOf(0, top, kWidth, kSettingRowHeight));
  fill(box(row, areaOf(kTextLeft, 0, kTextRight - kTextLeft, 1)), kLine);
  label(row, {&inter_regular_22, kText}, name, kTextLeft, kSettingRowBaseline);
  const std::string text = timeOfDay(time);
  label(row, {&inter_regular_22, kText}, text,
        kTimeLeft + (kTimeWidth - textWidth(text, &inter_regular_22)) / 2, kSettingRowBaseline);
  // By reference into chosen_, which lives as long as the buttons.
  stepButton(row, kEarlierLeft, "\u2212", [this, &time, other] {
    time = stepped(time, -kStep, other);
    showRows();
  });
  stepButton(row, kLaterLeft, "+", [this, &time, other] {
    time = stepped(time, kStep, other);
    showRows();
  });
}

void NightHoursScreen::save() {
  // Copies: a successful save destroys this screen.
  const auto store = actions_.save;
  const NightHours chosen = chosen_;
  if (store(chosen)) return;
  lv_label_set_text(hint_, "Could not save, Night Hours are unchanged");
  lv_obj_set_style_text_color(hint_, colorOf(kWarn), LV_PART_MAIN);
}
