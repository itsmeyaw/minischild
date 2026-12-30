#include <unity.h>

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../immediate_runner.h"
#include "board/board_controller.h"
#include "settings/settings_store.h"
#include "simulator/fake_update_source.h"
#include "simulator/fake_wifi.h"
#include "simulator/memory_screen.h"
#include "view/touchscreen/setup_screens.h"
#include "view/touchscreen/touchscreen_board_view.h"

// Tue 29 Dec 2026, 14:32:00 in Munich
static const time_t NOW = 1798551120;

// A time of that day, or of the next for an hour past 23.
static time_t at(int hour, int minute, int second = 0) {
  return NOW + ((hour * 60 + minute) - (14 * 60 + 32)) * 60 + second;
}

class FakeClock : public Clock {
 public:
  time_t current = NOW;

  time_t now() override { return current; }
};

// The six Departures of the approved design, seen from the clock's time.
class FakeProvider : public DepartureProvider {
 public:
  explicit FakeProvider(const FakeClock& clock) : clock_(clock) {}
  bool offline = false;

  FetchResult fetch() override {
    if (offline) return FetchError{"offline"};
    return DepartureBoard{
        "Marienplatz",
        clock_.current,
        {due("U3", "Moosach", 2), due("S1", "Flughafen/Freising", 4, 3 * 60),
         due("U6", "Garching-Forschungszentrum", 6), canceled("S8", "Herrsching", 9),
         due("U3", "F\u00fcrstenried West", 9), due("19", "Pasing Bf", 12)}};
  }
  void select(const BoardSelection& /*selection*/) override {}

 private:
  Departure due(const char* route, const char* headsign, int minutes, int delay = 0) const {
    const time_t due = clock_.current + minutes * 60;
    return {route,
            headsign,
            "1",
            due - delay,
            ScheduleRelationship::Scheduled,
            StopTimeEvent{due, delay}};
  }
  Departure canceled(const char* route, const char* headsign, int minutes) const {
    return {
        route,       headsign, "1", clock_.current + minutes * 60, ScheduleRelationship::Skipped,
        std::nullopt};
  }

  const FakeClock& clock_;
};

class FakeLookups : public SetupLookups {
 public:
  StationSearchResult searchStations(const std::string& /*text*/) override {
    return std::vector<Station>{};
  }
  RouteDirectionListResult routeDirections(const std::string& /*stationId*/) override {
    return std::vector<RouteDirection>{};
  }
  PlatformListResult platforms(const BoardSelection& /*selection*/) override {
    return StationPlatforms{};
  }
};

class FakeBackend : public SettingsBackend {
 public:
  std::optional<std::string> document;
  bool broken = false;

  std::optional<std::string> read() override { return document; }
  bool write(const std::string& written) override {
    if (broken) return false;
    document = written;
    return true;
  }
};

// Remembers every level the screen was set to.
class FakeBacklight : public Backlight {
 public:
  std::vector<int> levels;

  void set(int percent) override { levels.push_back(percent); }
  int percent() const { return levels.empty() ? -1 : levels.back(); }
};

static Settings storedSettings() { return {{"de:09162:2", {}, {}}, "home", "secret123", {}, ""}; }

struct Fixture {
  Fixture(const Settings& stored, time_t now) {
    clock.current = now;
    settings.save(stored);
    wifi.current = stored.wifiSsid;
    setup = std::make_unique<SetupScreens>(
        SetupServices{lookups, runner, wifi, settings, clock, backlight, updater}, controller,
        view);
  }

  MemoryScreen screen;
  FakeClock clock;
  FakeProvider provider{clock};
  FakeLookups lookups;
  FakeBackend backend;
  FakeBacklight backlight;
  ImmediateRunner runner;
  FakeWifi wifi;
  SettingsStore settings{backend, {}};
  FakeUpdateSource source;
  Updater updater{source, runner, {"v1.0.0", true, ""}};
  TouchscreenBoardView view;
  BoardController controller{provider, view, clock, runner, {}};
  std::unique_ptr<SetupScreens> setup;
};

static std::unique_ptr<Fixture> f;

// As the Device's loop does, and long enough for the screen to follow.
static void run() {
  f->controller.tick();
  MemoryScreen::wait(200);
}

static void startAt(time_t now, const Settings& stored = storedSettings()) {
  f.reset();
  f = std::make_unique<Fixture>(stored, now);
  run();
}

static void moveClockTo(time_t now) {
  f->clock.current = now;
  run();
}

void setUp() {}
void tearDown() { f.reset(); }

static bool shows(const std::string& text) {
  const std::vector<std::string> texts = MemoryScreen::texts();
  return std::find(texts.begin(), texts.end(), text) != texts.end();
}

static void assertShows(const std::string& text) {
  TEST_ASSERT_TRUE_MESSAGE(shows(text), text.c_str());
}

static void assertImage(const char* name) {
  TEST_ASSERT_TRUE_MESSAGE(
      MemoryScreen::matches(std::string("test_screen_night/reference/") + name + ".png"), name);
}

static void tapBoard() {
  MemoryScreen::tap(240, 160);
  MemoryScreen::wait(200);
}

static void tapSettingsButton() {
  MemoryScreen::tap(404, 22);
  MemoryScreen::wait(200);
}

void test_the_screen_dims_and_brightens_at_the_right_minute() {
  startAt(at(21, 59, 59));
  TEST_ASSERT_EQUAL(80, f->backlight.percent());

  moveClockTo(at(22, 0));
  TEST_ASSERT_EQUAL(20, f->backlight.percent());
  assertImage("night");

  moveClockTo(at(30, 59, 59));
  TEST_ASSERT_EQUAL(20, f->backlight.percent());
  moveClockTo(at(31, 0));
  TEST_ASSERT_EQUAL(80, f->backlight.percent());
}

void test_it_dims_to_the_stored_level_and_times() {
  Settings stored = storedSettings();
  stored.display = {60, 5, {true, 15 * 60, 16 * 60}};
  startAt(NOW, stored);
  TEST_ASSERT_EQUAL(60, f->backlight.percent());

  moveClockTo(at(15, 0));
  TEST_ASSERT_EQUAL(5, f->backlight.percent());
}

void test_old_data_at_night() {
  startAt(at(22, 49));
  f->provider.offline = true;
  moveClockTo(at(22, 53));

  assertShows("No connection, last updated 22:49");
  assertImage("night_old_data");
}

void test_no_connection_at_night() {
  startAt(at(14, 0));
  f->provider.offline = true;
  moveClockTo(at(23, 0));

  assertShows("No connection, still trying");
  assertImage("night_no_connection");
}

// Before the clock is set nothing is known to be at night.
void test_nothing_dims_while_the_time_is_unknown() {
  startAt(22 * 3600);

  TEST_ASSERT_EQUAL(80, f->backlight.percent());
}

// The restart for an update must not light up the bedroom.
void test_a_start_at_night_never_shows_the_day_level() {
  startAt(at(27, 0));

  TEST_ASSERT_EQUAL(1, f->backlight.levels.size());
  TEST_ASSERT_EQUAL(20, f->backlight.percent());
  assertImage("night_after_restart");
}

void test_a_touch_at_night_only_brightens() {
  startAt(at(23, 0));

  tapBoard();
  TEST_ASSERT_EQUAL(80, f->backlight.percent());
  TEST_ASSERT_FALSE(shows("Settings"));
  assertImage("night_woken");

  tapBoard();
  assertShows("Settings");
}

void test_the_first_touch_does_nothing_where_the_settings_button_would_be() {
  startAt(at(23, 0));

  tapSettingsButton();
  tapSettingsButton();

  TEST_ASSERT_FALSE(f->setup->isOpen());
  assertShows("Settings");
}

void test_a_drag_that_wakes_the_screen_does_nothing_else() {
  startAt(at(23, 0));

  MemoryScreen::drag(240, 250, 60);
  MemoryScreen::wait(200);

  TEST_ASSERT_EQUAL(80, f->backlight.percent());
  TEST_ASSERT_FALSE(shows("Settings"));
}

void test_it_is_night_again_30_seconds_after_the_last_touch() {
  startAt(at(23, 0));
  tapBoard();

  MemoryScreen::wait(29 * 1000);
  TEST_ASSERT_EQUAL(80, f->backlight.percent());
  tapBoard();
  MemoryScreen::wait(29 * 1000);
  TEST_ASSERT_EQUAL(80, f->backlight.percent());
  MemoryScreen::wait(2000);
  TEST_ASSERT_EQUAL(20, f->backlight.percent());

  tapBoard();
  TEST_ASSERT_FALSE(shows("Settings"));
}

void test_a_setup_screen_stays_bright_until_it_is_left() {
  startAt(at(23, 0));
  tapBoard();
  tapBoard();
  tapSettingsButton();

  MemoryScreen::wait(90 * 1000);
  TEST_ASSERT_TRUE(f->setup->isOpen());
  TEST_ASSERT_EQUAL(80, f->backlight.percent());
  MemoryScreen::wait(31 * 1000);
  TEST_ASSERT_FALSE(f->setup->isOpen());
  TEST_ASSERT_EQUAL(20, f->backlight.percent());
}

static void openSettings() {
  tapBoard();
  tapSettingsButton();
}

static void tapBrightnessRow() {
  MemoryScreen::tap(240, 268);
  MemoryScreen::wait(200);
}

static void openBrightness() {
  openSettings();
  tapBrightnessRow();
}

// The steps 0 to 8 of the day level and of the night level.
static void tapDayStep(int step) {
  MemoryScreen::tap(48 + 48 * step, 114);
  MemoryScreen::wait(50);
}
static void tapNightStep(int step) {
  MemoryScreen::tap(48 + 48 * step, 210);
  MemoryScreen::wait(50);
}
static void tapBack() {
  MemoryScreen::tap(24, 26);
  MemoryScreen::wait(200);
}
static void tapSave() {
  MemoryScreen::tap(404, 26);
  MemoryScreen::wait(200);
}

void test_brightness_shows_both_levels() {
  startAt(NOW);
  openSettings();
  assertShows("80%, night 20%");
  tapBrightnessRow();

  assertShows("80%");
  assertShows("20%");
  TEST_ASSERT_EQUAL(80, f->backlight.percent());
  assertImage("brightness");
  TEST_ASSERT_GREATER_OR_EQUAL_INT(44, MemoryScreen::smallestTouchHeight());
}

// Also at noon: the level being set is the one on the screen.
void test_the_screen_shows_the_level_being_set() {
  startAt(NOW);
  openBrightness();

  tapNightStep(1);
  TEST_ASSERT_EQUAL(8, f->backlight.percent());
  assertShows("8%");
  tapDayStep(8);
  TEST_ASSERT_EQUAL(100, f->backlight.percent());
  MemoryScreen::wait(5000);
  TEST_ASSERT_EQUAL(100, f->backlight.percent());
}

void test_the_lowest_step_is_the_lowest_readable_level() {
  startAt(NOW);
  openBrightness();

  tapDayStep(0);

  TEST_ASSERT_EQUAL(kMinBacklight, f->backlight.percent());
  assertImage("brightness_lowest");
}

void test_leaving_without_saving_restores_what_was() {
  startAt(NOW);
  openBrightness();
  tapDayStep(0);

  tapBack();
  TEST_ASSERT_EQUAL(80, f->backlight.percent());

  tapBrightnessRow();
  assertShows("80%");
  tapDayStep(0);
  MemoryScreen::wait(121 * 1000);

  TEST_ASSERT_FALSE(f->setup->isOpen());
  TEST_ASSERT_EQUAL(80, f->backlight.percent());
  TEST_ASSERT_EQUAL(80, f->settings.load().display.dayBacklight);
}

void test_saved_levels_are_kept_and_used() {
  startAt(NOW);
  openBrightness();
  tapDayStep(6);
  tapNightStep(0);

  tapSave();

  TEST_ASSERT_FALSE(f->setup->isOpen());
  TEST_ASSERT_EQUAL(60, f->backlight.percent());
  TEST_ASSERT_EQUAL(60, f->settings.load().display.dayBacklight);
  TEST_ASSERT_EQUAL(5, f->settings.load().display.nightBacklight);
  TEST_ASSERT_EQUAL_STRING("de:09162:2", f->settings.load().boardSelection.stationId.c_str());
  moveClockTo(at(23, 0));
  MemoryScreen::wait(31 * 1000);
  TEST_ASSERT_EQUAL(5, f->backlight.percent());
}

void test_levels_that_cannot_be_saved_are_said_so() {
  startAt(NOW);
  openBrightness();
  tapDayStep(6);
  f->backend.broken = true;

  tapSave();

  TEST_ASSERT_TRUE(f->setup->isOpen());
  assertShows("Could not save, the brightness is unchanged");
  assertImage("brightness_save_failed");
  tapBack();
  TEST_ASSERT_EQUAL(80, f->backlight.percent());
}

// Below the first screenful: it takes a scroll to see all of it.
static void tapNightHoursRow() {
  MemoryScreen::drag(240, 250, 150);
  MemoryScreen::wait(200);
  MemoryScreen::tap(240, 248);
  MemoryScreen::wait(200);
}

static void openNightHours() {
  openSettings();
  tapNightHoursRow();
}

static void tap(int x, int y) {
  MemoryScreen::tap(x, y);
  MemoryScreen::wait(50);
}
static void toggleNightHours() { tap(240, 78); }
static void earlierStart() { tap(312, 130); }
static void laterStart() { tap(440, 130); }
static void earlierEnd() { tap(312, 182); }
static void laterEnd() { tap(440, 182); }

// The drag starts on a row, which must not open.
void test_the_settings_scroll_to_the_last_row_without_opening_one() {
  startAt(NOW);
  openSettings();

  MemoryScreen::drag(240, 250, 150);
  MemoryScreen::wait(200);

  assertShows("Settings");
  assertShows("Night Hours");
  assertImage("settings_scrolled");
}

void test_night_hours_show_start_and_end() {
  startAt(NOW);
  openSettings();
  assertShows("22:00 to 07:00");
  tapNightHoursRow();

  assertShows("On");
  assertShows("22:00");
  assertShows("07:00");
  assertImage("night_hours");
  TEST_ASSERT_GREATER_OR_EQUAL_INT(44, MemoryScreen::smallestTouchHeight());
}

void test_start_and_end_move_by_half_an_hour_across_midnight() {
  startAt(NOW);
  openNightHours();

  earlierStart();
  assertShows("21:30");
  for (int i = 0; i < 5; i++) laterStart();
  assertShows("00:00");
  earlierStart();
  assertShows("23:30");
  laterEnd();
  assertShows("07:30");
}

// Equal times could mean all day or never: a step goes past the other one.
void test_start_and_end_cannot_be_the_same() {
  Settings stored = storedSettings();
  stored.display.nightHours = {true, 6 * 60 + 30, 7 * 60};
  startAt(NOW, stored);
  openNightHours();

  laterStart();
  assertShows("07:30");
  earlierStart();
  assertShows("06:30");
  earlierEnd();
  assertShows("06:00");
}

void test_night_hours_turned_off_never_dim() {
  startAt(NOW);
  openNightHours();

  toggleNightHours();
  assertShows("Off");
  TEST_ASSERT_FALSE(shows("22:00"));
  assertImage("night_hours_off");
  tapSave();
  moveClockTo(at(23, 0));
  MemoryScreen::wait(31 * 1000);

  TEST_ASSERT_EQUAL(80, f->backlight.percent());
  openSettings();
  assertShows("Off");
}

void test_saved_night_hours_are_used() {
  startAt(NOW);
  openNightHours();
  for (int i = 0; i < 14; i++) earlierStart();  // 15:00

  tapSave();
  TEST_ASSERT_FALSE(f->setup->isOpen());
  TEST_ASSERT_EQUAL(15 * 60, f->settings.load().display.nightHours.start);
  moveClockTo(at(15, 0));
  MemoryScreen::wait(31 * 1000);

  TEST_ASSERT_EQUAL(20, f->backlight.percent());
}

void test_leaving_keeps_the_old_night_hours() {
  startAt(NOW);
  openNightHours();
  toggleNightHours();

  tapBack();
  assertShows("22:00 to 07:00");
  TEST_ASSERT_TRUE(f->settings.load().display.nightHours.on);
}

void test_night_hours_that_cannot_be_saved_are_said_so() {
  startAt(NOW);
  openNightHours();
  laterStart();
  f->backend.broken = true;

  tapSave();

  assertShows("Could not save, Night Hours are unchanged");
  assertImage("night_hours_save_failed");
  tapBack();
  assertShows("22:00 to 07:00");
}

int main() {
  // Munich time, spelt out in the rule so that macOS and Linux agree.
  setenv("TZ", kMunichTimeZone, 1);
  tzset();
  UNITY_BEGIN();
  RUN_TEST(test_the_screen_dims_and_brightens_at_the_right_minute);
  RUN_TEST(test_it_dims_to_the_stored_level_and_times);
  RUN_TEST(test_old_data_at_night);
  RUN_TEST(test_no_connection_at_night);
  RUN_TEST(test_nothing_dims_while_the_time_is_unknown);
  RUN_TEST(test_a_start_at_night_never_shows_the_day_level);
  RUN_TEST(test_a_touch_at_night_only_brightens);
  RUN_TEST(test_the_first_touch_does_nothing_where_the_settings_button_would_be);
  RUN_TEST(test_a_drag_that_wakes_the_screen_does_nothing_else);
  RUN_TEST(test_it_is_night_again_30_seconds_after_the_last_touch);
  RUN_TEST(test_a_setup_screen_stays_bright_until_it_is_left);
  RUN_TEST(test_brightness_shows_both_levels);
  RUN_TEST(test_the_screen_shows_the_level_being_set);
  RUN_TEST(test_the_lowest_step_is_the_lowest_readable_level);
  RUN_TEST(test_leaving_without_saving_restores_what_was);
  RUN_TEST(test_saved_levels_are_kept_and_used);
  RUN_TEST(test_levels_that_cannot_be_saved_are_said_so);
  RUN_TEST(test_the_settings_scroll_to_the_last_row_without_opening_one);
  RUN_TEST(test_night_hours_show_start_and_end);
  RUN_TEST(test_start_and_end_move_by_half_an_hour_across_midnight);
  RUN_TEST(test_start_and_end_cannot_be_the_same);
  RUN_TEST(test_night_hours_turned_off_never_dim);
  RUN_TEST(test_saved_night_hours_are_used);
  RUN_TEST(test_leaving_keeps_the_old_night_hours);
  RUN_TEST(test_night_hours_that_cannot_be_saved_are_said_so);
  return UNITY_END();
}
