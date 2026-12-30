#include "platforms_screen.h"

#include <inter_fonts.h>

#include <algorithm>
#include <cctype>
#include <string_view>
#include <utility>

#include "widgets.h"

namespace {
using namespace widgets;

constexpr int32_t kLineHeight = 24;

size_t digitsAt(std::string_view text, size_t at) {
  size_t end = at;
  while (end < text.size() && std::isdigit(static_cast<unsigned char>(text[end]))) end++;
  return end - at;
}

// As text, but with numbers by their value: 2 before 10, "Pos. 3" before "Pos. 12".
bool comesBefore(std::string_view a, std::string_view b) {
  size_t at = std::mismatch(a.begin(), a.end(), b.begin(), b.end()).first - a.begin();
  // Back to the start of the number they differ in.
  while (at > 0 && std::isdigit(static_cast<unsigned char>(a[at - 1]))) at--;
  const size_t first = digitsAt(a, at);
  const size_t second = digitsAt(b, at);
  if (first > 0 && second > 0 && first != second) return first < second;
  return a.compare(at, std::string_view::npos, b, at, std::string_view::npos) < 0;
}

bool contains(const std::vector<std::string>& names, const std::string& name) {
  return std::find(names.begin(), names.end(), name) != names.end();
}
}  // namespace

PlatformsScreen::PlatformsScreen(lv_obj_t* page, SetupLookups& lookups, JobRunner& runner,
                                 BoardSelection saved, Actions actions)
    : saved_(std::move(saved)),
      save_(std::move(actions.save)),
      choices_(page, runner, "Platforms", {actions.back, actions.failed}) {
  choices_.lookUp<StationPlatforms>(
      "Loading Platforms\u2026",
      [&lookups, selection = saved_] { return lookups.platforms(selection); },
      [this](const StationPlatforms& due) { found(due); });
}

void PlatformsScreen::found(const StationPlatforms& due) {
  // The chosen ones stay, or saving at a quiet hour would drop them.
  listed_ = saved_.platforms;
  for (const std::string& name : due.names) {
    if (!contains(listed_, name)) listed_.push_back(name);
  }
  std::sort(listed_.begin(), listed_.end(), comesBefore);
  int32_t top = explain(due.someWithout && !listed_.empty());
  if (listed_.empty()) {
    choices_.showStatus("No Platforms to choose right now", kDim);
    return;
  }
  for (const std::string& name : listed_) {
    addRow(name, contains(due.names, name), top);
    top += ChoiceList::kRowHeight;
  }
  choices_.offerSave([this](const std::vector<bool>& chosen) { return store(chosen); });
}

// Says where the list comes from, so that a Platform missing from it can be understood. Returns
// the height this takes.
int32_t PlatformsScreen::explain(bool someWithout) {
  std::vector<std::string> lines{saved_.routeDirectionIds.empty()
                                     ? "From the next departures at this Station."
                                     : "From your Route Directions' next departures.",
                                 "Missing one? Look again when it is in use."};
  if (someWithout) lines.emplace_back("Choosing hides departures without a Platform.");
  int32_t baseline = 20;
  for (const std::string& line : lines) {
    label(choices_.list(), {&inter_regular_20, kDim}, line, kMargin, baseline);
    baseline += kLineHeight;
  }
  return baseline - 20 + 6;
}

void PlatformsScreen::addRow(const std::string& name, bool due, int32_t top) {
  lv_obj_t* row = choices_.addRow(top, contains(saved_.platforms, name));
  fill(box(row, areaOf(kMargin, 0, kTextRight - kMargin, 1)), kLine);
  int32_t right = ChoiceList::kMarkLeft - kMargin;
  if (!due) {
    const Style dim{&inter_regular_20, kDim};
    const char* note = "No departure soon";
    const int32_t left = right - textWidth(note, dim.font);
    label(row, dim, note, left, ChoiceList::kRowBaseline);
    right = left - kMargin;
  }
  fittedLabel(row, {&inter_regular_22, kText}, name, {kMargin, right, ChoiceList::kRowBaseline});
}

bool PlatformsScreen::store(const std::vector<bool>& chosen) {
  std::vector<std::string> names;
  for (size_t i = 0; i < listed_.size(); i++) {
    if (chosen[i]) names.push_back(listed_[i]);
  }
  // A copy: a successful save destroys this screen.
  const auto save = save_;
  return save(names);
}
