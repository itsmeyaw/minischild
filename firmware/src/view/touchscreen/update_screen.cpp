#include "update_screen.h"

#include <inter_fonts.h>

#include <algorithm>
#include <utility>

#include "update/update_message.h"
#include "widgets.h"

namespace {
using namespace widgets;

constexpr int32_t kRowTop = 52;
constexpr int32_t kRowBaseline = kRowTop + kSettingRowBaseline;
constexpr int32_t kMessageBaseline = kRowBaseline + kSettingRowHeight;
constexpr int32_t kDetailBaseline = kMessageBaseline + 30;
}  // namespace

UpdateScreen::UpdateScreen(lv_obj_t* page, Updater& updater, std::function<void()> back)
    : updater_(updater), shown_(updater.status().state) {
  backButton(page, std::move(back));
  label(page, {&inter_semibold_22, kText}, "Version", kTextLeft, 34);
  // Over the whole page, but not in the way of the back button: it takes no touches itself.
  body_ = box(page, areaOf(0, 0, kWidth, kHeight));
  show();
}

void UpdateScreen::tick() {
  if (updater_.status().state == shown_) return;
  shown_ = updater_.status().state;
  show();
}

void UpdateScreen::show() {
  lv_obj_clean(body_);
  const UpdateStatus status = updater_.status();
  textButton(body_, {kTextRight - 120, 4}, {&inter_regular_20, updater_.canCheck() ? kText : kDim},
             "Check", [this] {
               updater_.check();
               tick();
             });
  fill(box(body_, areaOf(kTextLeft, kRowTop, kTextRight - kTextLeft, 1)), kLine);
  const std::string name = "Installed";
  label(body_, {&inter_regular_22, kText}, name, kTextLeft, kRowBaseline);
  const int32_t left = kTextLeft + textWidth(name, &inter_regular_22) + 24;
  const int32_t width = std::min(textWidth(status.running, &inter_regular_20), kTextRight - left);
  fittedLabel(body_, {&inter_regular_20, kDim}, status.running,
              {kTextRight - width, kTextRight, kRowBaseline});
  fill(box(body_, areaOf(kTextLeft, kRowTop + kSettingRowHeight, kTextRight - kTextLeft, 1)),
       kLine);
  const UpdateMessage message = updateMessage(status);
  fittedLabel(body_, {&inter_regular_22, message.warn ? kWarn : kText}, message.text,
              {kTextLeft, kTextRight, kMessageBaseline});
  fittedLabel(body_, {&inter_regular_20, kDim}, message.detail,
              {kTextLeft, kTextRight, kDetailBaseline});
}
