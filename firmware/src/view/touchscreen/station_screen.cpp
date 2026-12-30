#include "station_screen.h"

#include <inter_fonts.h>

#include <algorithm>
#include <cctype>
#include <utility>
#include <variant>

#include "keyboard.h"
#include "widgets.h"

namespace {
using namespace widgets;

constexpr uint32_t kPause = 400;  // ms without a key before searching
constexpr size_t kLetters = 3;    // fewer match too much to be of use
constexpr int32_t kTextLeft = 60;
constexpr int32_t kTextRight = kWidth - kMargin;
constexpr int32_t kRowHeight = 44;
constexpr int32_t kRowBaseline = 29;
constexpr int32_t kFieldWidth = 424;
constexpr int32_t kClearLeft = kFieldWidth - 48;

const char* const kHint = "Type at least 3 letters of the Station name";

std::string trimmed(const std::string& text) {
  const size_t first = text.find_first_not_of(' ');
  if (first == std::string::npos) return "";
  return text.substr(first, text.find_last_not_of(' ') - first + 1);
}

bool longEnough(const std::string& query) {
  return query.size() - std::count(query.begin(), query.end(), ' ') >= kLetters;
}
}  // namespace

StationScreen::StationScreen(lv_obj_t* page, SetupLookups& lookups, JobRunner& runner,
                             Actions actions)
    : lookups_(lookups),
      runner_(runner),
      actions_(std::move(actions)),
      field_(box(page, areaOf(48, 4, kFieldWidth, 44))),
      list_(scrollList(page, areaOf(0, 52, kWidth, 3 * kRowHeight))) {
  backButton(page, actions_.back);
  fill(field_, kKey);
  lv_obj_set_style_radius(field_, 6, LV_PART_MAIN);
  createKeyboard(page, [this](const std::string& key) { typed(key); });
  showField();
  showMessage(kHint, kDim);
}

void StationScreen::tick() {
  if (waiting_ && lv_tick_elaps(changedAt_) >= kPause) search();
}

// Names start with capitals, so the keys need no shift: each word gets one.
void StationScreen::typed(const std::string& key) {
  if (key == kDeleteKey) {
    if (!text_.empty()) text_.pop_back();
  } else if (key == " ") {
    if (!text_.empty() && text_.back() != ' ') text_ += ' ';
  } else {
    const bool startsWord = text_.empty() || text_.back() == ' ';
    const std::string letter =
        startsWord ? key : std::string(1, static_cast<char>(std::tolower(key[0])));
    if (textWidth(text_ + letter, &inter_regular_22) < kClearLeft - 16) text_ += letter;
  }
  changed();
}

void StationScreen::changed() {
  showField();
  const std::string query = trimmed(text_);
  if (query == query_) return;
  query_ = query;
  ++*wanted_;
  waiting_ = longEnough(query_);
  changedAt_ = lv_tick_get();
  showMessage(waiting_ ? "Searching\u2026" : kHint, kDim);
}

void StationScreen::search() {
  waiting_ = false;
  runner_.run([this, &lookups = lookups_, wanted = wanted_, mine = wanted_->load(), query = query_,
               failed = actions_.failed]() -> JobRunner::Apply {
    // Typing went on while this waited its turn: do not hold up the next search.
    if (*wanted != mine) return [] {};
    return [this, wanted, mine, failed, result = lookups.searchStations(query)] {
      if (const auto* error = std::get_if<FetchError>(&result)) failed(*error);
      if (*wanted == mine) found(result);
    };
  });
}

void StationScreen::found(const StationSearchResult& result) {
  if (std::holds_alternative<FetchError>(result)) {
    query_.clear();  // so that any further key searches again
    showMessage("No connection, type or delete to try again", kWarn);
    return;
  }
  stations_ = std::get<std::vector<Station>>(result);
  if (stations_.empty()) {
    showMessage("No Station found", kDim);
  } else {
    showStations("");
  }
}

void StationScreen::showField() {
  lv_obj_clean(field_);
  constexpr int32_t kBaseline = 30;
  int32_t caret = 12;
  if (text_.empty()) {
    label(field_, {&inter_regular_22, kDim}, "Station name", caret + 6, kBaseline);
  } else {
    label(field_, {&inter_regular_22, kText}, text_, caret, kBaseline);
    caret += textWidth(text_, &inter_regular_22) + 2;
    lv_obj_t* clear = tappable(field_, areaOf(kClearLeft, 0, 48, 44), [this] {
      text_.clear();
      changed();
    });
    icon(clear, Icon::Clear, 12, 10, kDim);
  }
  fill(box(field_, areaOf(caret, 10, 2, 24)), kText);
}

void StationScreen::showMessage(const std::string& message, uint32_t color) {
  stations_.clear();
  lv_obj_scroll_to_y(list_, 0, LV_ANIM_OFF);
  lv_obj_clean(list_);
  label(list_, {&inter_regular_20, color}, message, kTextLeft, kRowBaseline);
}

// The Stations found, below a message if there is one.
void StationScreen::showStations(const std::string& message) {
  lv_obj_scroll_to_y(list_, 0, LV_ANIM_OFF);
  lv_obj_clean(list_);
  int32_t top = 0;
  if (!message.empty()) {
    label(list_, {&inter_regular_20, kWarn}, message, kTextLeft, kRowBaseline);
    top = kRowHeight;
  }
  for (size_t i = 0; i < stations_.size(); i++) {
    lv_obj_t* row = tappable(list_, areaOf(0, top, kWidth, kRowHeight), [this, i] { pick(i); });
    if (top > 0) fill(box(row, areaOf(kTextLeft, 0, kTextRight - kTextLeft, 1)), kLine);
    fittedLabel(row, {&inter_regular_20, kText}, stations_[i].name,
                {kTextLeft, kTextRight, kRowBaseline});
    top += kRowHeight;
  }
}

void StationScreen::pick(size_t index) {
  // Copies: a successful choice destroys this screen.
  const Station station = stations_[index];
  const auto choose = actions_.pick;
  if (!choose(station)) showStations("Could not save, the Station is unchanged");
}
