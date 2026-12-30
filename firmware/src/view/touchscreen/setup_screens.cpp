#include "view/touchscreen/setup_screens.h"

#include <inter_fonts.h>
#include <lvgl.h>

#include <algorithm>
#include <string>
#include <utility>

#include "brightness_screen.h"
#include "night_hours_screen.h"
#include "night_shift.h"
#include "platforms_screen.h"
#include "route_directions_screen.h"
#include "station_screen.h"
#include "update_screen.h"
#include "util/wipe.h"
#include "widgets.h"
#include "wifi_screen.h"

namespace {
using namespace widgets;

constexpr uint32_t kButtonTime = 5 * 1000;   // ms the settings button stays
constexpr uint32_t kSetupTime = 120 * 1000;  // ms without a touch before the board returns
constexpr int32_t kListTop = 52;
// Lower than other rows, so that the list's edge cuts through a row's words: there is more below.
constexpr int32_t kRowHeight = 48;
constexpr int32_t kRowBaseline = 31;

// One setting: its name, and what it is now.
void setting(lv_obj_t* list, int32_t index, const std::string& name, const std::string& value,
             std::function<void()> open) {
  lv_obj_t* row = settingRow(list, index, std::move(open));
  lv_obj_set_y(row, index * kRowHeight);
  lv_obj_set_height(row, kRowHeight);
  label(row, {&inter_regular_22, kText}, name, kTextLeft, kRowBaseline);
  const int32_t left = kTextLeft + textWidth(name, &inter_regular_22) + 24;
  const int32_t width = std::min(textWidth(value, &inter_regular_20), kTextRight - left);
  fittedLabel(row, {&inter_regular_20, kDim}, value,
              {kTextRight - width, kTextRight, kRowBaseline});
}

// What a list to choose from is set to.
std::string chosenOf(const std::vector<std::string>& list) {
  return list.empty() ? "All" : std::to_string(list.size()) + " chosen";
}
}  // namespace

class SetupScreens::Screens {
 public:
  Screens(const SetupServices& services, BoardController& controller, TouchscreenBoardView& board)
      : services_(services),
        controller_(controller),
        board_(board),
        night_(services.clock, services.backlight, board) {
    createBoardTouch();
    page_ = box(lv_layer_top(), areaOf(0, 0, kWidth, kHeight));
    fill(page_, kGround);
    lv_obj_set_clickable(page_, true);  // nothing below reacts while a setup screen shows
    lv_obj_set_hidden(page_, true);
    lv_timer_create(
        [](lv_timer_t* timer) { static_cast<Screens*>(lv_timer_get_user_data(timer))->tick(); },
        100, this);
    startSetup();
    updateNight();  // at once: a restart at night must not light up the room
  }

  bool isOpen() const { return !lv_obj_is_hidden(page_); }
  bool isFirstStart() const { return firstStart_; }
  bool keepsNetwork() const { return hasNetwork_ && !wifi_; }
  bool mayRestart() const { return !isOpen() || update_; }
  std::optional<FetchError> takeError() { return std::exchange(error_, std::nullopt); }

 private:
  // The whole Departure Board as one touch area, and the button that a touch brings up.
  void createBoardTouch() {
    lv_obj_t* board = tappable(lv_layer_top(), areaOf(0, 0, kWidth, kHeight), [this] {
      if (!wakingTouch_) lv_obj_set_hidden(header_, false);
    });
    // At night this area is all there is to touch, and the first touch only brightens.
    lv_obj_add_event_cb(
        board,
        [](lv_event_t* event) {
          auto* screens = static_cast<Screens*>(lv_event_get_user_data(event));
          screens->wakingTouch_ = screens->night_.isNightLook();
          screens->updateNight();
        },
        LV_EVENT_PRESSED, this);
    lv_obj_set_style_bg_opa(board, LV_OPA_TRANSP, LV_STATE_PRESSED);
    header_ = box(lv_layer_top(), areaOf(0, 0, kWidth, 44));
    fill(header_, kGround);
    lv_obj_set_hidden(header_, true);
    textButton(header_, {kTextRight - 120, 0}, {&inter_regular_20, kText}, "Settings",
               [this] { showSettings(); });
  }

  // Takes a first start up where it was left.
  void startSetup() {
    Settings stored = services_.settings.load();
    wipe(stored.wifiPassword);
    display_ = stored.display;
    board_.setStationName(stored.stationName);
    hasNetwork_ = !stored.wifiSsid.empty();
    firstStart_ = stored.boardSelection.stationId.empty();
    if (!firstStart_) return;
    if (hasNetwork_) {
      showStation();
    } else {
      showWifi();
    }
  }

  void updateNight() { night_.update(display_, isOpen(), preview_); }

  void tick() {
    const uint32_t idle = lv_display_get_inactive_time(nullptr);
    if (idle > kButtonTime) lv_obj_set_hidden(header_, true);
    if (idle > kSetupTime && isOpen() && !firstStart_) close();
    if (station_) station_->tick();
    if (wifi_) wifi_->tick();
    updateNight();
    if (update_) update_->tick();
  }

  void emptyPage() {
    station_.reset();
    routes_.reset();
    platforms_.reset();
    brightness_.reset();
    nightHours_.reset();
    preview_.reset();
    update_.reset();
    if (wifi_) {
      wifi_.reset();
      rejoin();  // also when the WiFi was left in the middle of a join
    }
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
    Settings stored = services_.settings.load();
    wipe(stored.wifiPassword);
    setting(list, 0, "WiFi", printableName(stored.wifiSsid), [this] { showWifi(); });
    setting(list, 1, "Station", board_.stationName(), [this] { showStation(); });
    setting(list, 2, "Route Directions", chosenOf(stored.boardSelection.routeDirectionIds),
            [this] { showRouteDirections(); });
    setting(list, 3, "Platforms", chosenOf(stored.boardSelection.platforms),
            [this] { showPlatforms(); });
    setting(list, 4, "Brightness",
            std::to_string(display_.dayBacklight) + "%, night " +
                std::to_string(display_.nightBacklight) + "%",
            [this] { showBrightness(); });
    const NightHours& night = display_.nightHours;
    setting(list, 5, "Night Hours",
            night.on ? timeOfDay(night.start) + " to " + timeOfDay(night.end) : "Off",
            [this] { showNightHours(); });
    setting(list, 6, "Version", services_.updater.status().running, [this] { showUpdate(); });
  }

  void showUpdate() {
    emptyPage();
    update_ = std::make_unique<UpdateScreen>(page_, services_.updater, [this] { showSettings(); });
  }

  void showBrightness() {
    emptyPage();
    brightness_ = std::make_unique<BrightnessScreen>(
        page_, display_,
        BrightnessScreen::Actions{[this] { showSettings(); },
                                  [this](int percent) {
                                    preview_ = percent;
                                    updateNight();
                                  },
                                  [this](const DisplaySettings& chosen) { return keep(chosen); }});
  }

  void showNightHours() {
    emptyPage();
    nightHours_ = std::make_unique<NightHoursScreen>(
        page_, display_.nightHours,
        NightHoursScreen::Actions{[this] { showSettings(); },
                                  [this](const NightHours& hours) {
                                    DisplaySettings display = display_;
                                    display.nightHours = hours;
                                    return keep(display);
                                  }});
  }

  // Saves how the screen is to show, and goes back to the board; false if it could not be saved.
  bool keep(const DisplaySettings& display) {
    Settings chosen = services_.settings.load();
    chosen.display = display;
    const bool saved = services_.settings.save(chosen);
    wipe(chosen.wifiPassword);
    if (!saved) return false;
    display_ = display;
    close();
    return true;
  }

  // Where a screen goes back to: the settings, or on a first start the step before.
  void showWifi() {
    emptyPage();
    std::function<void()> back;
    if (hasNetwork_) {
      back = [this] { firstStart_ ? showStation() : showSettings(); };
    }
    wifi_ = std::make_unique<WifiScreen>(
        page_, services_.wifi,
        WifiScreen::Actions{back,
                            [this](const std::string& name, const std::string& password) {
                              return saveNetwork(name, password);
                            },
                            [this] { rejoin(); }});
  }

  bool saveNetwork(const std::string& name, const std::string& password) {
    Settings chosen = services_.settings.load();
    chosen.wifiSsid = name;
    chosen.wifiPassword = password;
    const bool saved = services_.settings.save(chosen);
    wipe(chosen.wifiPassword);
    if (!saved) return false;
    hasNetwork_ = true;
    if (firstStart_) {
      showStation();
    } else {
      showSettings();
    }
    return true;
  }

  void rejoin() {
    Settings stored = services_.settings.load();
    services_.wifi.use(stored.wifiSsid, stored.wifiPassword);
    wipe(stored.wifiPassword);
  }

  void showStation() {
    emptyPage();
    station_ = std::make_unique<StationScreen>(
        page_, services_.lookups, services_.runner,
        StationScreen::Actions{[this] { firstStart_ ? showWifi() : showSettings(); },
                               [this](const Station& station) { return choose(station); },
                               [this](const FetchError& error) { error_ = error; }});
  }

  bool choose(const Station& station) {
    Settings chosen = services_.settings.load();
    // The Route Directions and Platforms of the old Station do not exist at the new one.
    chosen.boardSelection = {station.id, {}, {}};
    chosen.stationName = station.name;
    if (!apply(chosen)) return false;
    firstStart_ = false;
    close();
    return true;
  }

  BoardSelection storedSelection() const {
    Settings stored = services_.settings.load();
    wipe(stored.wifiPassword);
    return stored.boardSelection;
  }

  void showRouteDirections() {
    emptyPage();
    routes_ = std::make_unique<RouteDirectionsScreen>(
        page_, services_.lookups, services_.runner, storedSelection(),
        RouteDirectionsScreen::Actions{[this] { showSettings(); },
                                       [this](const std::vector<std::string>& ids) {
                                         return chooseList(&BoardSelection::routeDirectionIds, ids);
                                       },
                                       [this](const FetchError& error) { error_ = error; }});
  }

  void showPlatforms() {
    emptyPage();
    platforms_ = std::make_unique<PlatformsScreen>(
        page_, services_.lookups, services_.runner, storedSelection(),
        PlatformsScreen::Actions{[this] { showSettings(); },
                                 [this](const std::vector<std::string>& names) {
                                   return chooseList(&BoardSelection::platforms, names);
                                 },
                                 [this](const FetchError& error) { error_ = error; }});
  }

  bool chooseList(std::vector<std::string> BoardSelection::* list,
                  const std::vector<std::string>& values) {
    Settings chosen = services_.settings.load();
    chosen.boardSelection.*list = values;
    if (!apply(chosen)) return false;
    close();
    return true;
  }

  // Saves a new Board Selection and shows it; false if it could not be saved.
  bool apply(Settings& chosen) {
    const bool saved = services_.settings.save(chosen);
    wipe(chosen.wifiPassword);
    if (!saved) return false;
    controller_.select(chosen.boardSelection);
    board_.setStationName(chosen.stationName);
    return true;
  }

  SetupServices services_;
  BoardController& controller_;
  TouchscreenBoardView& board_;
  lv_obj_t* header_ = nullptr;  // hides the board's header while the settings button shows
  lv_obj_t* page_ = nullptr;    // the setup screen, over everything
  std::unique_ptr<StationScreen> station_;
  std::unique_ptr<RouteDirectionsScreen> routes_;
  std::unique_ptr<PlatformsScreen> platforms_;
  std::unique_ptr<WifiScreen> wifi_;
  std::unique_ptr<BrightnessScreen> brightness_;
  std::unique_ptr<NightHoursScreen> nightHours_;
  std::optional<int> preview_;  // the level being chosen
  NightShift night_;
  DisplaySettings display_;   // as saved
  bool wakingTouch_ = false;  // the touch on the board began at night
  std::unique_ptr<UpdateScreen> update_;
  bool firstStart_ = false;
  bool hasNetwork_ = false;  // one is saved
  std::optional<FetchError> error_;
};

SetupScreens::SetupScreens(const SetupServices& services, BoardController& controller,
                           TouchscreenBoardView& board)
    : screens_(std::make_unique<Screens>(services, controller, board)) {}

SetupScreens::~SetupScreens() = default;

bool SetupScreens::isOpen() const { return screens_->isOpen(); }

bool SetupScreens::isFirstStart() const { return screens_->isFirstStart(); }

bool SetupScreens::keepsNetwork() const { return screens_->keepsNetwork(); }

bool SetupScreens::mayRestart() const { return screens_->mayRestart(); }

std::optional<FetchError> SetupScreens::takeError() { return screens_->takeError(); }
