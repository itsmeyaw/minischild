#include "choice_list.h"

#include <inter_fonts.h>

#include <algorithm>

namespace {
using namespace widgets;

constexpr int32_t kStatusTop = 52;
constexpr int32_t kStatusHeight = 32;
constexpr int32_t kListTop = kStatusTop + kStatusHeight;
}  // namespace

ChoiceList::ChoiceList(lv_obj_t* page, JobRunner& runner, const std::string& title, Actions actions)
    : runner_(runner),
      actions_(std::move(actions)),
      button_(box(page, areaOf(kTextRight - 120, 4, 120, 44))),
      status_(box(page, areaOf(0, kStatusTop, kWidth, kStatusHeight))),
      list_(scrollList(page, areaOf(0, kListTop, kWidth, kHeight - kListTop))) {
  backButton(page, actions_.back);
  label(page, {&inter_semibold_22, kText}, title, kTextLeft, 34);
}

lv_obj_t* ChoiceList::addRow(int32_t top, bool chosen) {
  const size_t index = chosen_.size();
  lv_obj_t* row =
      tappable(list_, areaOf(0, top, kWidth, kRowHeight), [this, index] { toggle(index); });
  chosen_.push_back(chosen);
  marks_.push_back(
      box(row, areaOf(kMarkLeft, (kRowHeight - kCheckSize) / 2, kCheckSize, kCheckSize)));
  showCheck(marks_.back(), chosen);
  return row;
}

void ChoiceList::offerSave(std::function<bool(const std::vector<bool>&)> store) {
  store_ = std::move(store);
  textButton(button_, {0, 0}, {&inter_regular_20, kText}, "Save", [this] { save(); });
  showChoice();
}

void ChoiceList::showStatus(const std::string& message, uint32_t color) {
  lv_obj_clean(status_);
  label(status_, {&inter_regular_20, color}, message, kMargin, 22);
}

void ChoiceList::showLoading(const std::string& message) {
  lv_obj_clean(button_);
  showStatus(message, kDim);
}

void ChoiceList::offerRetry(std::function<void()> retry) {
  showStatus("No connection, tap Retry to try again", kWarn);
  textButton(button_, {0, 0}, {&inter_regular_20, kText}, "Retry", std::move(retry));
}

void ChoiceList::showChoice() {
  const auto count = std::count(chosen_.begin(), chosen_.end(), true);
  if (count == 0) {
    showStatus("None chosen, so the board shows all", kDim);
  } else {
    showStatus(std::to_string(count) + " chosen, the board shows only " +
                   (count == 1 ? "that one" : "these"),
               kDim);
  }
}

void ChoiceList::toggle(size_t index) {
  chosen_[index] = !chosen_[index];
  showCheck(marks_[index], chosen_[index]);
  showChoice();
}

void ChoiceList::save() {
  // Copies: a successful save destroys this screen.
  const auto store = store_;
  const std::vector<bool> chosen = chosen_;
  if (!store(chosen)) showStatus("Could not save, the choice is unchanged", kWarn);
}
