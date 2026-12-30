#include "wifi_screen.h"

#include <inter_fonts.h>

#include <utility>

#include "keyboard.h"
#include "util/wipe.h"
#include "widgets.h"

namespace {
using namespace widgets;

constexpr uint32_t kSearchTime = 20 * 1000;  // ms before a search has failed
constexpr uint32_t kJoinTime = 20 * 1000;    // ms before a join has failed
constexpr uint32_t kRetryPause = 1000;       // ms between the tries of one join
constexpr size_t kShortest = 8;              // of a WPA password
constexpr size_t kLongest = 63;
constexpr int32_t kListTop = 52;
constexpr int32_t kMessageBaseline = 29;  // below the header, as in a list
constexpr int32_t kFieldWidth = 424;
constexpr int32_t kShowLeft = kFieldWidth - 72;
constexpr int32_t kClearLeft = kShowLeft - 48;
constexpr int32_t kEntryTop = 96;

const char* textOf(JoinResult result) {
  switch (result) {
    case JoinResult::WrongPassword:
      return "Wrong password";
    case JoinResult::OutOfReach:
      return "Network out of reach";
    default:
      return "Could not connect";
  }
}

// The end of a password that is longer than the field, where the typing happens.
std::string endThatFits(const std::string& text, int32_t width) {
  if (textWidth(text, &inter_regular_22) <= width) return text;
  size_t from = 1;
  while (textWidth("\u2026" + text.substr(from), &inter_regular_22) > width) from++;
  return "\u2026" + text.substr(from);
}

void title(lv_obj_t* page) { label(page, {&inter_semibold_22, kText}, "WiFi", kTextLeft, 34); }

// A line of its own under the header.
void line(lv_obj_t* parent, const Style& style, const std::string& text) {
  fittedLabel(parent, style, text, {kTextLeft, kTextRight, kMessageBaseline});
}
}  // namespace

WifiScreen::WifiScreen(lv_obj_t* page, WifiRadio& radio, Actions actions)
    : page_(page), radio_(radio), actions_(std::move(actions)) {
  scan();
  showList();
}

WifiScreen::~WifiScreen() { wipe(password_); }

void WifiScreen::tick() {
  if (view_ == View::Joining) {
    awaitJoin();
  } else if (searching_) {
    awaitSearch();
  } else if (view_ == View::List && radio_.joined() != joinedShown_) {
    showNetworks();
  }
}

// A try can fail for a passing reason, which the owner cannot tell from a real one: it is made
// again while there is time. A wrong password and a network out of reach are said at once.
void WifiScreen::awaitJoin() {
  std::optional<JoinResult> result = radio_.joinResult();
  if (lv_tick_elaps(since_) >= kJoinTime) {
    if (!result) result = JoinResult::Failed;
  } else if (result == JoinResult::Failed) {
    retry();
    return;
  }
  if (result) joinEnded(*result);
}

void WifiScreen::retry() {
  if (!failedAt_) {
    failedAt_ = lv_tick_get();
  } else if (lv_tick_elaps(*failedAt_) >= kRetryPause) {
    failedAt_.reset();
    radio_.join(network_.name, password_);
  }
}

void WifiScreen::awaitSearch() {
  std::optional<WifiScan> found = radio_.scanned();
  if (!found && lv_tick_elaps(since_) >= kSearchTime) found = WifiScan{true, {}};
  if (!found) return;
  searching_ = false;
  searchFailed_ = found->failed;
  networks_ = listedNetworks(std::move(found->networks));
  if (view_ == View::List) showNetworks();
}

void WifiScreen::scan() {
  searching_ = true;
  since_ = lv_tick_get();
  radio_.scan();
}

void WifiScreen::showList(const std::string& notice) {
  view_ = View::List;
  notice_ = notice;
  lv_obj_clean(page_);
  if (actions_.back) backButton(page_, actions_.back);
  title(page_);
  textButton(page_, {kTextRight - 120, 4}, {&inter_regular_20, kText}, "Refresh", [this] {
    if (searching_) return;
    notice_.clear();
    scan();
    showNetworks();
  });
  list_ = scrollList(page_, areaOf(0, kListTop, kWidth, kHeight - kListTop));
  showNetworks();
}

void WifiScreen::showNetworks() {
  lv_obj_scroll_to_y(list_, 0, LV_ANIM_OFF);
  lv_obj_clean(list_);
  joinedShown_ = radio_.joined();
  if (searching_) {
    line(list_, {&inter_regular_20, kDim}, "Searching\u2026");
    return;
  }
  if (searchFailed_) {
    line(list_, {&inter_regular_20, kWarn}, "Search failed, tap Refresh to try again");
    return;
  }
  int32_t index = 0;
  if (!notice_.empty()) {
    line(list_, {&inter_regular_20, kWarn}, notice_);
    index = 1;
  }
  if (networks_.empty()) {
    lv_obj_t* none = box(list_, areaOf(0, index * kSettingRowHeight, kWidth, kSettingRowHeight));
    line(none, {&inter_regular_20, kDim}, "No networks found");
  }
  for (size_t i = 0; i < networks_.size(); i++, index++) {
    const WifiNetwork& network = networks_[i];
    lv_obj_t* row = settingRow(list_, index, [this, i] { pick(i); });
    const char* state = network.security == WifiSecurity::Open ? "Open" : "Password";
    if (network.name == joinedShown_) state = "Joined";
    const int32_t left = kTextRight - textWidth(state, &inter_regular_20);
    label(row, {&inter_regular_20, kDim}, state, left, kSettingRowBaseline);
    fittedLabel(row, {&inter_regular_22, kText}, printableName(network.name),
                {kTextLeft, left - 24, kSettingRowBaseline});
  }
}

void WifiScreen::pick(size_t index) {
  network_ = networks_[index];
  wipe(password_);
  revealed_ = false;
  if (needsPassword()) {
    showPassword();
  } else {
    join();
  }
}

void WifiScreen::showPassword(const std::string& error) {
  view_ = View::Password;
  lv_obj_clean(page_);
  backButton(page_, [this] {
    wipe(password_);
    showList();
  });
  field_ = box(page_, areaOf(48, 4, kFieldWidth, 44));
  fill(field_, kKey);
  lv_obj_set_style_radius(field_, 6, LV_PART_MAIN);
  message_ = box(page_, areaOf(0, kListTop, kWidth, kEntryTop - kListTop));
  entry_ = box(page_, areaOf(0, kEntryTop, kWidth, 44));
  createPasswordKeyboard(page_, [this](const std::string& key) { typed(key); });
  showField();
  showMessage(error);
  showEntry();
}

void WifiScreen::showMessage(const std::string& error) {
  lv_obj_clean(message_);
  if (error.empty()) {
    line(message_, {&inter_regular_20, kDim}, "Password for " + printableName(network_.name));
  } else {
    line(message_, {&inter_regular_20, kWarn}, error);
  }
}

void WifiScreen::typed(const std::string& key) {
  if (key == kDeleteKey) {
    if (!password_.empty()) password_.pop_back();
  } else if (password_.size() < kLongest) {
    password_ += key;
  }
  showMessage("");
  showField();
  showEntry();
}

void WifiScreen::showField() {
  lv_obj_clean(field_);
  constexpr int32_t kBaseline = 30;
  int32_t caret = 12;
  if (password_.empty()) {
    label(field_, {&inter_regular_22, kDim}, "Password", caret + 6, kBaseline);
  } else {
    std::string shown = revealed_ ? password_ : std::string(password_.size(), '*');
    const std::string end = endThatFits(shown, kClearLeft - 16);
    label(field_, {&inter_regular_22, kText}, end, caret, kBaseline);
    caret += textWidth(end, &inter_regular_22) + 2;
    wipe(shown);
    lv_obj_t* clear = tappable(field_, areaOf(kClearLeft, 0, 48, 44), [this] {
      wipe(password_);
      typed(kDeleteKey);
    });
    icon(clear, Icon::Clear, 12, 10, kDim);
  }
  fill(box(field_, areaOf(caret, 10, 2, 24)), kText);
  lv_obj_t* reveal = tappable(field_, areaOf(kShowLeft, 0, 72, 44), [this] {
    revealed_ = !revealed_;
    showField();
  });
  const char* word = revealed_ ? "Hide" : "Show";
  label(reveal, {&inter_regular_20, kDim}, word, (72 - textWidth(word, &inter_regular_20)) / 2,
        kBaseline);
}

void WifiScreen::showEntry() {
  lv_obj_clean(entry_);
  const bool enough = password_.size() >= kShortest;
  if (!enough) {
    label(entry_, {&inter_regular_20, kDim}, "At least 8 characters", kTextLeft, 28);
  }
  textButton(entry_, {kTextRight - 120, 0}, {&inter_regular_20, enough ? kText : kDim}, "Join",
             [this] {
               if (password_.size() >= kShortest) join();
             });
}

void WifiScreen::join() {
  view_ = View::Joining;
  since_ = lv_tick_get();
  failedAt_.reset();
  lv_obj_clean(page_);
  backButton(page_, [this] { cancel(); });
  title(page_);
  lv_obj_t* body = box(page_, areaOf(0, kListTop, kWidth, kEntryTop - kListTop));
  line(body, {&inter_regular_20, kDim}, "Joining " + printableName(network_.name) + "\u2026");
  radio_.join(network_.name, password_);
}

void WifiScreen::cancel() {
  actions_.rejoin();
  if (needsPassword()) {
    showPassword();
  } else {
    showList();
  }
}

void WifiScreen::joinEnded(JoinResult result) {
  if (result != JoinResult::Joined) {
    failed(textOf(result));
    return;
  }
  // Copies: a successful save destroys this screen.
  const auto save = actions_.save;
  const std::string name = network_.name;
  std::string password = password_;
  const bool saved = save(name, password);
  wipe(password);
  if (!saved) failed("Could not save, WiFi is unchanged");
}

void WifiScreen::failed(const std::string& why) {
  actions_.rejoin();
  if (needsPassword()) {
    showPassword(why);
  } else {
    showList(why);
  }
}
