#include "brightness_screen.h"

#include <inter_fonts.h>

#include <string>
#include <utility>

#include "widgets.h"

namespace {
using namespace widgets;

constexpr int32_t kDayTop = 56;
constexpr int32_t kNightTop = 152;
constexpr int32_t kNameBaseline = 24;
constexpr int32_t kStepsTop = 36;   // below the name
constexpr int32_t kStepWidth = 48;  // as a key of the keyboard
constexpr int32_t kStepHeight = 44;
constexpr int32_t kStepsLeft = (kWidth - kStepWidth * kBacklightLevels.size()) / 2;
constexpr int32_t kHintBaseline = 288;
}  // namespace

BrightnessScreen::BrightnessScreen(lv_obj_t* page, const DisplaySettings& saved, Actions actions)
    : actions_(std::move(actions)),
      chosen_(saved),
      hint_(box(page, areaOf(0, kHintBaseline - 24, kWidth, 32))) {
  backButton(page, actions_.back);
  label(page, {&inter_semibold_22, kText}, "Brightness", kTextLeft, 34);
  textButton(page, {kTextRight - 120, 4}, {&inter_regular_20, kText}, "Save", [this] { save(); });
  addLevel({&chosen_.dayBacklight, box(page, areaOf(0, kDayTop, kWidth, kStepsTop + kStepHeight))},
           "Day", kDayTop);
  addLevel(
      {&chosen_.nightBacklight, box(page, areaOf(0, kNightTop, kWidth, kStepsTop + kStepHeight))},
      "Night Hours", kNightTop);
  label(hint_, {&inter_regular_20, kDim}, "Tap a step to try it. Save keeps both.", kMargin, 24);
}

void BrightnessScreen::addLevel(const Level& level, const char* name, int32_t top) {
  lv_obj_set_y(level.steps, top);
  showSteps(level, name);
}

// Draws the name, the percentage and the steps, lit up to the chosen one.
void BrightnessScreen::showSteps(const Level& level, const char* name) {
  lv_obj_clean(level.steps);
  label(level.steps, {&inter_regular_22, kText}, name, kMargin, kNameBaseline);
  const std::string percent = std::to_string(*level.percent) + "%";
  label(level.steps, {&inter_regular_20, kDim}, percent,
        kTextRight - textWidth(percent, &inter_regular_20), kNameBaseline);
  int32_t left = kStepsLeft;
  for (const int step : kBacklightLevels) {
    lv_obj_t* key = tappable(level.steps, areaOf(left, kStepsTop, kStepWidth, kStepHeight),
                             [this, level, name, step] {
                               *level.percent = step;
                               actions_.preview(step);
                               showSteps(level, name);
                             });
    lv_obj_t* face = box(key, areaOf(2, 2, kStepWidth - 4, kStepHeight - 4));
    fill(face, step <= *level.percent ? kDim : kKey);
    lv_obj_set_style_radius(face, 5, LV_PART_MAIN);
    left += kStepWidth;
  }
}

void BrightnessScreen::save() {
  // Copies: a successful save destroys this screen.
  const auto store = actions_.save;
  const DisplaySettings chosen = chosen_;
  if (store(chosen)) return;
  lv_obj_clean(hint_);
  label(hint_, {&inter_regular_20, kWarn}, "Could not save, the brightness is unchanged", kMargin,
        24);
}
