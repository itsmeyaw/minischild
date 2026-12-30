#include "view/touchscreen/setup_screens.h"

#include <inter_fonts.h>
#include <lvgl.h>

#include <algorithm>
#include <string>
#include <utility>

#include "station_screen.h"
#include "widgets.h"

namespace {
using namespace widgets;

constexpr uint32_t kButtonTime = 5 * 1000;   // ms the settings button stays
constexpr uint32_t kSetupTime = 120 * 1000;  // ms without a touch before the board returns
constexpr int32_t kListTop = 52;
constexpr int32_t kRowHeight = 52;
constexpr int32_t kRowBaseline = 33;
constexpr int32_t kTextLeft = 60;
constexpr int32_t kTextRight = kWidth - kMargin;

// One setting: its name, and what it is now. Later settings are further rows.
void settingRow(lv_obj_t* list, int index, const std::string& name, const std::string& value,
                std::function<void()> open) {
  lv_obj_t* row =
      tappable(list, areaOf(0, index * kRowHeight, kWidth, kRowHeight), std::move(open));
  fill(box(row, areaOf(kTextLeft, 0, kTextRight - kTextLeft, 1)), kLine);
  label(row, {&inter_regular_22, kText}, name, kTextLeft, kRowBaseline);
  const int32_t left = kTextLeft + textWidth(name, &inter_regular_22) + 24;
  const int32_t width = std::min(textWidth(value, &inter_regular_20), kTextRight - left);
  fittedLabel(row, {&inter_regular_20, kDim}, value,
              {kTextRight - width, kTextRight, kRowBaseline});
}
}  // namespace

class SetupScreens::Screens {
 public:
  Screens(SetupLookups& lookups, JobRunner& runner, SettingsStore& settings,
          BoardController& controller, TouchscreenBoardView& board)
      : lookups_(lookups),
        runner_(runner),
        settings_(settings),
        controller_(controller),
        board_(board) {
    createBoardTouch();
    page_ = box(lv_layer_top(), areaOf(0, 0, kWidth, kHeight));
    fill(page_, kGround);
    lv_obj_set_clickable(page_, true);  // nothing below reacts while a setup screen shows
    lv_obj_set_hidden(page_, true);
    lv_timer_create(
        [](lv_timer_t* timer) { static_cast<Screens*>(lv_timer_get_user_data(timer))->tick(); },
        100, this);
  }

  bool isOpen() const { return !lv_obj_is_hidden(page_); }
  std::optional<FetchError> takeError() { return std::exchange(error_, std::nullopt); }

 private:
  // The whole Departure Board as one touch area, and the button that a touch brings up.
  void createBoardTouch() {
    lv_obj_t* board = tappable(lv_layer_top(), areaOf(0, 0, kWidth, kHeight),
                               [this] { lv_obj_set_hidden(header_, false); });
    lv_obj_set_style_bg_opa(board, LV_OPA_TRANSP, LV_STATE_PRESSED);
    header_ = box(lv_layer_top(), areaOf(0, 0, kWidth, 44));
    fill(header_, kGround);
    lv_obj_set_hidden(header_, true);
    lv_obj_t* button =
        tappable(header_, areaOf(kTextRight - 120, 0, 120, 44), [this] { showSettings(); });
    lv_obj_t* face = box(button, areaOf(0, 4, 120, 36));
    fill(face, kKey);
    lv_obj_set_style_radius(face, 6, LV_PART_MAIN);
    label(face, {&inter_regular_20, kText}, "Settings",
          (120 - textWidth("Settings", &inter_regular_20)) / 2, 25);
  }

  void tick() {
    const uint32_t idle = lv_display_get_inactive_time(nullptr);
    if (idle > kButtonTime) lv_obj_set_hidden(header_, true);
    if (idle > kSetupTime && isOpen()) close();
    if (station_) station_->tick();
  }

  void emptyPage() {
    station_.reset();
    lv_obj_clean(page_);
    lv_obj_set_hidden(page_, false);
  }

  void close() {
    emptyPage();
    lv_obj_set_hidden(page_, true);
    lv_obj_set_hidden(header_, true);
  }

  void showSettings() {
    emptyPage();
    backButton(page_, [this] { close(); });
    label(page_, {&inter_semibold_22, kText}, "Settings", kTextLeft, 34);
    lv_obj_t* list = scrollList(page_, areaOf(0, kListTop, kWidth, kHeight - kListTop));
    settingRow(list, 0, "Station", board_.stationName(), [this] { showStation(); });
  }

  void showStation() {
    emptyPage();
    station_ = std::make_unique<StationScreen>(
        page_, lookups_, runner_,
        StationScreen::Actions{[this] { showSettings(); },
                               [this](const Station& station) { return choose(station); },
                               [this](const FetchError& error) { error_ = error; }});
  }

  bool choose(const Station& station) {
    Settings chosen = settings_.load();
    // The Route Directions and Platforms of the old Station do not exist at the new one.
    chosen.boardSelection = {station.id, {}, {}};
    if (!settings_.save(chosen)) return false;
    controller_.select(chosen.boardSelection);
    board_.setStationName(station.name);
    close();
    return true;
  }

  SetupLookups& lookups_;
  JobRunner& runner_;
  SettingsStore& settings_;
  BoardController& controller_;
  TouchscreenBoardView& board_;
  lv_obj_t* header_ = nullptr;  // hides the board's header while the settings button shows
  lv_obj_t* page_ = nullptr;    // the setup screen, over everything
  std::unique_ptr<StationScreen> station_;
  std::optional<FetchError> error_;
};

SetupScreens::SetupScreens(SetupLookups& lookups, JobRunner& runner, SettingsStore& settings,
                           BoardController& controller, TouchscreenBoardView& board)
    : screens_(std::make_unique<Screens>(lookups, runner, settings, controller, board)) {}

SetupScreens::~SetupScreens() = default;

bool SetupScreens::isOpen() const { return screens_->isOpen(); }

std::optional<FetchError> SetupScreens::takeError() { return screens_->takeError(); }
