#include <unity.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "board/board_controller.h"
#include "settings/settings_store.h"
#include "simulator/fake_update_source.h"
#include "simulator/fake_wifi.h"
#include "simulator/memory_screen.h"
#include "view/touchscreen/setup_screens.h"
#include "view/touchscreen/touchscreen_board_view.h"

// Tue 29 Dec 2026, 14:32:00 in Munich
static const time_t NOW = 1798551120;

class FakeProvider : public DepartureProvider {
 public:
  std::string station = "Marienplatz";
  bool offline = false;
  std::vector<BoardSelection> selections;
  int fetches = 0;
  std::vector<Departure> more;  // besides the one on Platform 1

  FetchResult fetch() override {
    fetches++;
    if (offline) return FetchError{"offline"};
    const Departure departure{"U3",        "Moosach", "1", NOW + 120, ScheduleRelationship::NoData,
                              std::nullopt};
    std::vector<Departure> departures{departure};
    departures.insert(departures.end(), more.begin(), more.end());
    return DepartureBoard{station, NOW, departures};
  }
  void select(const BoardSelection& selection) override { selections.push_back(selection); }
};

class FakeClock : public Clock {
 public:
  time_t current = NOW;

  time_t now() override { return current; }
};

class FakeLookups : public SetupLookups {
 public:
  std::map<std::string, StationSearchResult> answers;
  std::vector<std::string> requests;

  StationSearchResult searchStations(const std::string& text) override {
    requests.push_back(text);
    const auto found = answers.find(text);
    if (found != answers.end()) return found->second;
    return std::vector<Station>{};
  }

  RouteDirectionListResult directions = std::vector<RouteDirection>{};
  std::vector<std::string> askedFor;  // Station IDs

  RouteDirectionListResult routeDirections(const std::string& stationId) override {
    askedFor.push_back(stationId);
    return directions;
  }

  PlatformListResult due = StationPlatforms{};
  std::vector<BoardSelection> askedPlatformsFor;

  PlatformListResult platforms(const BoardSelection& selection) override {
    askedPlatformsFor.push_back(selection);
    return due;
  }
};

class FakeBackend : public SettingsBackend {
 public:
  explicit FakeBackend(std::optional<std::string> stored) : document(std::move(stored)) {}

  std::optional<std::string> document;
  bool broken = false;

  std::optional<std::string> read() override { return document; }
  bool write(const std::string& written) override {
    if (broken) return false;
    document = written;
    return true;
  }
};

// Runs jobs at once, or holds them until the test starts and applies them.
class FakeRunner : public JobRunner {
 public:
  bool holding = false;
  std::list<Job> jobs;
  std::list<Apply> results;

  void run(Job job) override {
    if (holding) {
      jobs.push_back(std::move(job));
    } else {
      job()();
    }
  }
  void poll() override {}

  // Does the slow part of the oldest waiting job.
  void start() {
    TEST_ASSERT_FALSE_MESSAGE(jobs.empty(), "no job waiting");
    results.push_back(jobs.front()());
    jobs.pop_front();
  }

  void applyNewest() {
    TEST_ASSERT_FALSE_MESSAGE(results.empty(), "no result waiting");
    results.back()();
    results.pop_back();
  }
};

static Settings storedSettings() {
  return {{"de:09162:2", {"ddb:920S1: :H"}, {"1"}}, "home", "secret123", {}, ""};
}

class FakeBacklight : public Backlight {
 public:
  void set(int /*percent*/) override {}
};

// Everything one test uses, made anew for each.
struct Fixture {
  explicit Fixture(const Settings& defaults, std::optional<std::string> document = std::nullopt,
                   const Firmware& firmware = {"v1.0.0", true, ""})
      : backend{std::move(document)},
        settings{backend, defaults},
        updater{source, runner, firmware} {
    wifi.networks = {{"cafe", -60, WifiSecurity::Open},
                     {"home", -40, WifiSecurity::Password},
                     {"neighbour", -70, WifiSecurity::Password}};
    wifi.passwords = {{"home", "secret123"}, {"neighbour", "letmein42"}};
    wifi.current = defaults.wifiSsid;
  }

  MemoryScreen screen;
  FakeProvider provider;
  FakeClock clock;
  FakeLookups lookups;
  FakeBackend backend;
  FakeRunner runner;
  FakeWifi wifi;
  FakeBacklight backlight;
  SettingsStore settings;
  FakeUpdateSource source;
  Updater updater;
  TouchscreenBoardView view;
  BoardController controller{provider, view, clock, runner,
                             storedSettings().boardSelection.platforms};
  std::unique_ptr<SetupScreens> setup = std::make_unique<SetupScreens>(
      SetupServices{lookups, runner, wifi, settings, clock, backlight, updater}, controller, view);
};

static std::unique_ptr<Fixture> f;

void setUp() {
  f = std::make_unique<Fixture>(storedSettings());
  f->controller.tick();
}

void tearDown() { f.reset(); }

static std::string joined() {
  std::string all = "|";
  for (const std::string& text : MemoryScreen::texts()) all += text + "|";
  return all;
}

static bool shows(const std::string& text) {
  return joined().find("|" + text + "|") != std::string::npos;
}

static void assertShows(const std::string& text) {
  TEST_ASSERT_TRUE_MESSAGE(shows(text), (text + " is not in " + joined()).c_str());
}

static void assertHides(const std::string& text) {
  TEST_ASSERT_FALSE_MESSAGE(shows(text), (text + " is in " + joined()).c_str());
}

static void assertImage(const char* name) {
  TEST_ASSERT_TRUE_MESSAGE(
      MemoryScreen::matches(std::string("test_screen_setup/reference/") + name + ".png"), name);
  TEST_ASSERT_GREATER_OR_EQUAL_INT(44, MemoryScreen::smallestTouchHeight());
}

// Where things are, in pixels.
static void tapBoard() { MemoryScreen::tap(240, 160); }
static void tapSettingsButton() { MemoryScreen::tap(404, 22); }
static void tapBack() { MemoryScreen::tap(24, 26); }
static void tapClear() { MemoryScreen::tap(448, 26); }
static void tapRow(int index) { MemoryScreen::tap(240, 74 + 44 * index); }
static void tapWifiSetting() { MemoryScreen::tap(240, 78); }
static void tapStationSetting() { MemoryScreen::tap(240, 130); }

// Taps the keys for text; '<' is delete.
static void type(const std::string& text) {
  static const std::string rows[] = {"qwertzuiop", "asdfghjkl", "yxcvbnm"};
  static const int firstKey[] = {24, 48, 96};
  for (const char letter : text) {
    if (letter == ' ') {
      MemoryScreen::tap(38, 296);
    } else if (letter == '<') {
      MemoryScreen::tap(444, 296);
    } else {
      for (int row = 0; row < 3; row++) {
        const size_t at = rows[row].find(letter);
        if (at != std::string::npos) {
          MemoryScreen::tap(firstKey[row] + 48 * static_cast<int>(at), 208 + 44 * row);
        }
      }
    }
  }
}

static void pause() { MemoryScreen::wait(600); }

static void openSettings() {
  tapBoard();
  tapSettingsButton();
}

static void openStationScreen() {
  openSettings();
  tapStationSetting();
}

static std::vector<Station> marienStations() {
  return {{"de:09162:2", "Marienplatz"},
          {"de:09162:20", "Marienplatz (Theatinerstra\u00dfe)"},
          {"de:09162:42", "Mariahilfplatz"}};
}

static void search(const std::string& text, std::vector<Station> found) {
  std::string query = text;
  query[0] = static_cast<char>(std::toupper(query[0]));
  f->lookups.answers.insert_or_assign(query, std::move(found));
  type(text);
  pause();
}

void test_a_tap_shows_the_settings_button_for_a_few_seconds() {
  assertHides("Settings");

  tapBoard();
  assertShows("Settings");
  assertImage("button");

  MemoryScreen::wait(3000);
  assertShows("Settings");
  MemoryScreen::wait(3000);
  assertHides("Settings");
  assertShows("14:32");
}

void test_settings_list_shows_the_current_station_and_goes_back() {
  openSettings();

  assertShows("Settings");
  assertShows("Station");
  assertShows("Marienplatz");
  assertHides("Moosach");
  assertImage("settings");

  tapBack();
  assertShows("Moosach");
  assertHides("Settings");
}

void test_the_board_keeps_updating_behind() {
  openSettings();

  f->clock.current = NOW + 60;
  f->controller.tick();
  tapBack();

  assertShows("14:33");
  assertShows("1");
}

void test_station_screen_asks_for_three_letters() {
  openStationScreen();

  assertShows("Station name");
  assertShows("Type at least 3 letters of the Station name");
  assertImage("station_empty");

  type("ma");
  pause();
  assertShows("Ma");
  assertShows("Type at least 3 letters of the Station name");
  TEST_ASSERT_TRUE(f->lookups.requests.empty());

  tapBack();
  assertShows("Settings");
}

void test_searches_once_after_a_pause_in_typing() {
  openStationScreen();

  type("mar");
  TEST_ASSERT_TRUE(f->lookups.requests.empty());
  pause();

  TEST_ASSERT_EQUAL(1, f->lookups.requests.size());
  TEST_ASSERT_EQUAL_STRING("Mar", f->lookups.requests[0].c_str());
}

void test_shows_the_stations_found() {
  openStationScreen();
  search("mari", marienStations());

  assertShows("Mari");
  assertShows("Marienplatz");
  assertShows("Marienplatz (Theatinerstra\u00dfe)");
  assertShows("Mariahilfplatz");
  assertImage("results");
}

void test_long_names_are_shortened_and_twenty_results_scroll() {
  openStationScreen();
  std::vector<Station> found{
      {"de:1", "Oberschlei\u00dfheim, Hochschule f\u00fcr angewandte Wissenschaften S\u00fcd"}};
  for (int i = 2; i <= 20; i++) found.push_back({"de:2", "Marktplatz " + std::to_string(i)});
  search("mark", found);

  assertShows("Oberschlei\u00dfheim, Hochschule f\u00fcr ange\u2026");
  assertHides("Marktplatz 20");
  assertImage("results_long");

  for (int i = 0; i < 8; i++) MemoryScreen::drag(240, 170, 60);
  assertShows("Marktplatz 20");
  assertImage("results_end");
}

void test_says_that_it_is_searching() {
  openStationScreen();
  f->runner.holding = true;
  type("mar");
  pause();

  assertShows("Searching\u2026");
  assertImage("searching");
}

void test_says_that_nothing_was_found() {
  openStationScreen();
  search("qxz", {});

  assertShows("No Station found");
  assertImage("no_results");
}

void test_says_that_there_is_no_connection_and_typing_tries_again() {
  openStationScreen();
  f->lookups.answers.insert_or_assign("Mar", FetchError{"offline"});
  type("mar");
  pause();

  assertShows("No connection, type or delete to try again");
  assertImage("no_connection");

  f->lookups.answers.insert_or_assign("Mar", marienStations());
  type(" ");
  pause();
  assertShows("Mariahilfplatz");
}

void test_clear_and_delete_change_the_text() {
  openStationScreen();
  search("mari", marienStations());

  type("<");
  assertShows("Mar");
  assertHides("Marienplatz");
  tapClear();
  assertShows("Station name");
  assertShows("Type at least 3 letters of the Station name");
}

void test_a_search_that_has_not_started_is_dropped() {
  openStationScreen();
  f->runner.holding = true;
  type("mar");
  pause();
  type("i");
  pause();

  f->runner.start();
  f->runner.applyNewest();
  TEST_ASSERT_TRUE(f->lookups.requests.empty());
  f->runner.start();
  f->runner.applyNewest();

  TEST_ASSERT_EQUAL(1, f->lookups.requests.size());
  TEST_ASSERT_EQUAL_STRING("Mari", f->lookups.requests[0].c_str());
}

void test_an_older_answer_never_replaces_a_newer_one() {
  openStationScreen();
  f->lookups.answers.insert_or_assign("Mar", std::vector<Station>{{"de:1", "Old answer"}});
  f->lookups.answers.insert_or_assign("Mari", std::vector<Station>{{"de:2", "New answer"}});
  f->runner.holding = true;
  type("mar");
  pause();
  f->runner.start();  // the request runs, its answer is still on the way
  type("i");
  assertShows("Searching\u2026");
  pause();
  f->runner.start();

  f->runner.applyNewest();
  f->runner.applyNewest();

  assertShows("New answer");
  assertHides("Old answer");
}

void test_an_answer_after_leaving_the_screen_never_appears() {
  openStationScreen();
  f->lookups.answers.insert_or_assign("Mar", marienStations());
  f->runner.holding = true;
  type("mar");
  pause();
  f->runner.start();
  tapBack();

  f->runner.applyNewest();

  assertShows("Settings");
  assertHides("Mariahilfplatz");
}

void test_picking_a_station_saves_it_and_shows_its_board() {
  openStationScreen();
  search("mari", marienStations());
  f->provider.station = "Mariahilfplatz";

  tapRow(2);
  f->controller.tick();
  MemoryScreen::wait(50);

  const Settings saved = f->settings.load();
  TEST_ASSERT_EQUAL_STRING("de:09162:42", saved.boardSelection.stationId.c_str());
  TEST_ASSERT_TRUE(saved.boardSelection.routeDirectionIds.empty());
  TEST_ASSERT_TRUE(saved.boardSelection.platforms.empty());
  TEST_ASSERT_EQUAL_STRING("home", saved.wifiSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("secret123", saved.wifiPassword.c_str());
  TEST_ASSERT_EQUAL(1, f->provider.selections.size());
  TEST_ASSERT_EQUAL_STRING("de:09162:42", f->provider.selections[0].stationId.c_str());
  assertShows("Mariahilfplatz");
  assertShows("Moosach");
  assertHides("Station");

  openSettings();
  assertShows("Mariahilfplatz");
}

void test_the_picked_station_is_named_before_and_without_its_board() {
  openStationScreen();
  search("mari", marienStations());
  f->provider.offline = true;
  f->runner.holding = true;

  tapRow(2);
  f->controller.tick();
  MemoryScreen::wait(50);

  assertShows("Loading departures");
  assertShows("Mariahilfplatz");

  f->runner.start();  // the selection
  f->runner.start();  // the fetch, which fails
  f->runner.applyNewest();

  assertShows("No connection, still trying");
  assertShows("Mariahilfplatz");
}

void test_the_station_stays_named_when_an_old_board_runs_out() {
  f->provider.offline = true;
  f->clock.current = NOW + 10 * 60;
  f->controller.tick();
  MemoryScreen::wait(50);

  assertShows("No connection, still trying");
  assertShows("Marienplatz");
}

// Powers the Device off and on: everything anew but what is stored. Jobs are held from then on.
static void restart() {
  const std::optional<std::string> document = f->backend.document;
  f.reset();  // before the next: there is one screen
  f = std::make_unique<Fixture>(storedSettings(), document);
  f->runner.holding = true;
}

static void pickKoenigsplatz() {
  openStationScreen();
  search("koni", {{"de:09162:2", "K\u00f6nigsplatz"}});
  tapRow(0);
}

// The provider goes on saying Marienplatz; the name is the one picked in the search.
void test_the_picked_name_is_the_headers_after_a_restart() {
  pickKoenigsplatz();
  restart();

  f->controller.tick();
  assertShows("Loading departures");
  assertShows("K\u00f6nigsplatz");

  f->runner.start();
  f->runner.applyNewest();
  assertShows("Moosach");
  assertShows("K\u00f6nigsplatz");
  assertHides("Marienplatz");
}

void test_the_picked_name_shows_without_a_connection() {
  pickKoenigsplatz();
  restart();
  f->provider.offline = true;

  f->controller.tick();
  f->runner.start();
  f->runner.applyNewest();

  assertShows("No connection, still trying");
  assertShows("K\u00f6nigsplatz");
}

void test_an_old_stations_board_does_not_bring_back_its_name() {
  openStationScreen();
  search("mari", marienStations());
  f->runner.holding = true;
  f->clock.current = NOW + 60;
  f->controller.tick();
  f->runner.start();  // asked for Marienplatz, the answer is still on the way

  tapRow(2);
  f->controller.tick();
  f->runner.applyNewest();

  assertShows("Loading departures");
  assertShows("Mariahilfplatz");
  assertHides("Marienplatz");
}

void test_a_failed_save_says_so_and_keeps_the_old_station() {
  openStationScreen();
  search("mari", marienStations());
  f->backend.broken = true;

  tapRow(2);

  assertShows("Could not save, the Station is unchanged");
  assertShows("Marienplatz (Theatinerstra\u00dfe)");
  TEST_ASSERT_TRUE(f->provider.selections.empty());
  assertImage("save_failed");
  tapBack();
  assertShows("Marienplatz");

  f->backend.broken = false;
  tapStationSetting();
  search("mari", marienStations());
  tapRow(2);
  TEST_ASSERT_EQUAL(1, f->provider.selections.size());
}

void test_two_minutes_without_a_touch_return_to_the_board() {
  openStationScreen();

  MemoryScreen::wait(110 * 1000);
  assertShows("Station name");
  type("m");
  MemoryScreen::wait(110 * 1000);
  assertShows("M");
  MemoryScreen::wait(11 * 1000);

  assertShows("Moosach");
  assertHides("Station name");
  assertHides("Settings");
}

void test_long_names_fit_the_settings_list_and_the_text_field() {
  f->view.setStationName("Oberschlei\u00dfheim, Hochschule f\u00fcr angewandte Wissenschaften");
  openSettings();
  assertImage("settings_long");

  tapStationSetting();
  const std::string tooMuch(40, 'm');
  type(tooMuch);
  assertHides("M" + tooMuch.substr(1));
  assertImage("field_full");
}

// The last row: it takes a scroll to see all of it.
static void scrollToLastSetting() {
  MemoryScreen::drag(240, 250, 150);
  MemoryScreen::wait(200);
}
static void tapVersionSetting() {
  scrollToLastSetting();
  MemoryScreen::tap(240, 296);
}
static void tapCheck() { MemoryScreen::tap(404, 26); }

static void openVersionScreen() {
  openSettings();
  tapVersionSetting();
}

// Made anew with another firmware.
static void restart(const Firmware& firmware) {
  f.reset();
  f = std::make_unique<Fixture>(storedSettings(), std::nullopt, firmware);
  f->controller.tick();
}

// Presses Check, with a Release published, and waits for the screen to follow.
static void check() {
  tapCheck();
  MemoryScreen::wait(200);
}

void test_settings_name_the_version() {
  openSettings();
  scrollToLastSetting();

  assertShows("Version");
  assertShows("v1.0.0");

  tapVersionSetting();
  assertShows("Installed");
  assertShows("v1.0.0");
  assertShows("Check");
  assertImage("version");

  tapBack();
  assertShows("Settings");
}

void test_check_says_that_it_is_checking_and_then_that_it_is_up_to_date() {
  f->source.publish("v1.0.0");
  f->runner.holding = true;
  openVersionScreen();
  check();

  assertShows("Checking\u2026");
  assertImage("version_checking");

  f->runner.start();
  f->runner.applyNewest();
  MemoryScreen::wait(200);
  assertShows("Up to date");
  assertImage("version_up_to_date");
}

void test_check_says_that_nothing_is_published() {
  openVersionScreen();
  check();

  assertShows("No update published yet");
  assertImage("version_nothing");
}

void test_check_installs_a_newer_version() {
  f->source.publish("v1.1.0");
  f->runner.holding = true;
  openVersionScreen();
  check();
  f->runner.start();
  f->runner.applyNewest();
  MemoryScreen::wait(200);

  assertShows("Installing v1.1.0\u2026");
  assertShows("The Device restarts by itself");
  assertImage("version_installing");
  f->runner.start();
  f->runner.applyNewest();
  MemoryScreen::wait(200);
  TEST_ASSERT_TRUE(f->updater.restartDue());
  TEST_ASSERT_TRUE(f->setup->mayRestart());
}

void test_no_restart_while_another_setup_screen_is_open() {
  openSettings();
  tapStationSetting();
  TEST_ASSERT_FALSE(f->setup->mayRestart());

  MemoryScreen::wait(121 * 1000);
  TEST_ASSERT_TRUE(f->setup->mayRestart());
}

struct Failure {
  UpdateState result;
  const char* shown;
  const char* image;
};

void test_check_says_why_it_failed() {
  for (const Failure& failure :
       {Failure{UpdateState::Interrupted, "The download stopped", "version_interrupted"},
        Failure{UpdateState::Damaged, "The download was damaged", "version_damaged"},
        Failure{UpdateState::NotSaved, "It could not be saved", "version_not_saved"}}) {
    restart({"v1.0.0", true, ""});
    f->source.publish("v1.1.0");
    f->source.result = failure.result;
    openVersionScreen();
    check();

    assertShows(failure.shown);
    assertImage(failure.image);
  }
}

static void assertRefusal(const char* shown, const char* image) {
  openVersionScreen();
  check();

  assertShows(shown);
  assertImage(image);
}

void test_check_says_why_it_did_not_install() {
  f->source.publish("v1.1.0");
  f->source.files["manifest.json"] = {-1, ""};
  assertRefusal("No connection to the update server", "version_unreachable");

  restart({"v1.0.0", true, ""});
  f->source.publish("v1.1.0");
  f->source.files["manifest.sig"].body = "forged";
  assertRefusal("It is not signed by the maker", "version_not_signed");

  restart({"v1.0.0", true, ""});
  f->source.publish("v1.1.0", f->source.slot + 1);
  assertRefusal("It is too large for this Device", "version_too_big");

  restart({"v1.0.0", true, ""});
  f->source.publish("v1.1.0");
  f->source.files["manifest.json"].body = "{}";
  assertRefusal("This version cannot read it", "version_unreadable");
}

void test_a_version_on_trial_is_named_until_it_is_kept() {
  restart({"v1.1.0", true, "", true});
  f->source.publish("v1.2.0");
  openVersionScreen();

  assertShows("Trying out v1.1.0");
  assertShows("It is kept after 2 minutes on WiFi");
  assertImage("version_trial");
  check();
  TEST_ASSERT_TRUE(f->source.installed.empty());

  f->updater.kept();
  MemoryScreen::wait(200);

  assertShows("Installed");
  TEST_ASSERT_EQUAL(0, f->source.installed.size());
  assertImage("version_trial_kept");
}

void test_an_undone_version_is_installed_only_by_hand() {
  restart({"v1.0.0", true, "v1.1.0"});
  f->source.publish("v1.1.0");
  openVersionScreen();

  assertShows("v1.1.0 didn't work and was undone");
  assertImage("version_undone");

  assertShows("Check tries it again");

  check();
  assertShows("Installing v1.1.0\u2026");
  TEST_ASSERT_EQUAL_STRING("v1.1.0", f->source.installed.at(0).c_str());
}

void test_development_builds_and_builds_without_a_key_say_that_they_do_not_update() {
  restart({"v1.0.0-12-g1a2b3c4-dirty", true, ""});
  openVersionScreen();
  assertShows("Development build");
  assertShows("v1.0.0-12-g1a2b3c4-dirty");
  assertImage("version_development");
  check();
  assertShows("Development build");

  restart({"v1.0.0", false, ""});
  openVersionScreen();
  assertShows("Built without an update key");
  assertImage("version_no_key");
}

static void assertOpen(bool expected) { TEST_ASSERT_EQUAL(expected, f->setup->isOpen()); }

void test_tells_whether_a_setup_screen_is_open() {
  assertOpen(false);
  tapBoard();
  assertOpen(false);
  tapSettingsButton();
  assertOpen(true);
  tapStationSetting();
  assertOpen(true);

  MemoryScreen::wait(121 * 1000);
  assertOpen(false);
}

static std::string loggedError() {
  const std::optional<FetchError> error = f->setup->takeError();
  return error ? error->message : "";
}

void test_a_failed_search_is_handed_over_once_for_the_log() {
  openStationScreen();
  search("mari", marienStations());
  TEST_ASSERT_EQUAL_STRING("", loggedError().c_str());

  f->lookups.answers.insert_or_assign("Mar", FetchError{"HTTP -1: connection refused"});
  type("<");
  pause();

  TEST_ASSERT_EQUAL_STRING("HTTP -1: connection refused", loggedError().c_str());
  TEST_ASSERT_EQUAL_STRING("", loggedError().c_str());
}

// Typing on or leaving must not hide that a request failed.
void test_a_failed_search_that_is_no_longer_wanted_is_still_logged() {
  openStationScreen();
  f->lookups.answers.insert_or_assign("Mar", FetchError{"offline"});
  f->runner.holding = true;
  type("mar");
  pause();
  f->runner.start();
  tapBack();

  f->runner.applyNewest();

  TEST_ASSERT_EQUAL_STRING("offline", loggedError().c_str());
}

// The networks' rows, the buttons beside the header and the field, and the password's Join.
static void tapNetwork(int index) { MemoryScreen::tap(240, 78 + 52 * index); }
static void tapRefresh() { MemoryScreen::tap(404, 26); }
static void tapShow() { MemoryScreen::tap(436, 26); }
static void tapClearPassword() { MemoryScreen::tap(376, 26); }
static void tapJoin() { MemoryScreen::tap(404, 118); }

// A key of the password keyboard: its row, and its middle across the screen.
struct Key {
  int row;
  int x;
};

static void tapKey(Key key) { MemoryScreen::tap(key.x, 164 + 44 * key.row); }
static const Key kShiftKey{2, 36};
static const Key kEraseKey{2, 444};
static const Key kPageKey{3, 60};
static const Key kSpaceKey{3, 300};

// The characters of each page of the keyboard, by the row they are in.
static const char* const kPages[4][3] = {{"qwertzuiop", "asdfghjkl", "yxcvbnm"},
                                         {"QWERTZUIOP", "ASDFGHJKL", "YXCVBNM"},
                                         {"1234567890", "-/:;()&@\"$", ".,?!'#%"},
                                         {"[]{}^*+=<>", "\\_|~`", ".,?!'#%"}};
static const int kFirstKey[4][3] = {{24, 48, 96}, {24, 48, 96}, {24, 24, 96}, {24, 144, 96}};

static void changePage(int from, int to) {
  if (from == to) return;
  if (from >= 2) tapKey(kPageKey);  // back to small letters
  if (from == 1) tapKey(kShiftKey);
  if (to >= 2) tapKey(kPageKey);
  if (to == 1 || to == 3) tapKey(kShiftKey);
}

// Taps the character's key on this page, if it is there.
static bool tapCharacter(int page, char letter) {
  for (int row = 0; row < 3; row++) {
    const char* at = std::strchr(kPages[page][row], letter);
    if (at == nullptr) continue;
    tapKey({row, kFirstKey[page][row] + 48 * static_cast<int>(at - kPages[page][row])});
    return true;
  }
  return false;
}

static int pageOf(char letter) {
  for (int page = 0; page < 4; page++) {
    for (const char* row : kPages[page]) {
      if (std::strchr(row, letter) != nullptr) return page;
    }
  }
  TEST_FAIL_MESSAGE("no key for this character");
  return 0;
}

// Types on the password keyboard, starting from small letters and ending there.
static void typePassword(const std::string& text) {
  int page = 0;
  for (const char letter : text) {
    if (letter == ' ') {
      tapKey(kSpaceKey);
    } else if (!tapCharacter(page, letter)) {
      const int target = pageOf(letter);
      changePage(page, target);
      page = target;
      tapCharacter(page, letter);
    }
  }
  changePage(page, 0);
}

static void openWifiScreen() {
  openSettings();
  tapWifiSetting();
  MemoryScreen::wait(200);
}

// The networks are listed home, cafe, neighbour.
static void openPassword(int index) {
  openWifiScreen();
  tapNetwork(index);
}

static void answer() { MemoryScreen::wait(200); }

static void assertStored(const std::string& name, const std::string& password) {
  const Settings stored = f->settings.load();
  TEST_ASSERT_EQUAL_STRING(name.c_str(), stored.wifiSsid.c_str());
  TEST_ASSERT_EQUAL_STRING(password.c_str(), stored.wifiPassword.c_str());
}

void test_settings_name_the_network() {
  openSettings();

  assertShows("WiFi");
  assertShows("home");
  assertHides("secret123");
}

void test_networks_are_listed_with_the_joined_one_and_what_each_needs() {
  openWifiScreen();

  const std::string shown = joined();
  TEST_ASSERT_TRUE_MESSAGE(
      shown.find("|Joined|home|Open|cafe|Password|neighbour|") != std::string::npos, shown.c_str());
  assertImage("wifi_list");

  tapBack();
  assertShows("Station");
}

void test_says_that_it_is_searching_for_networks() {
  f->wifi.silent = true;
  openWifiScreen();

  assertShows("Searching\u2026");
  assertImage("wifi_searching");
}

void test_refresh_searches_again() {
  openWifiScreen();
  f->wifi.networks = {{"new one", -50, WifiSecurity::Open}};

  tapRefresh();
  answer();

  TEST_ASSERT_EQUAL(2, f->wifi.scans);
  assertShows("new one");
  assertHides("cafe");
}

void test_says_that_no_network_was_found() {
  f->wifi.networks.clear();
  openWifiScreen();

  assertShows("No networks found");
  assertImage("wifi_none");
}

void test_says_that_the_search_failed() {
  f->wifi.scanFails = true;
  openWifiScreen();

  assertShows("Search failed, tap Refresh to try again");
  assertImage("wifi_search_failed");

  f->wifi.scanFails = false;
  tapRefresh();
  answer();
  assertShows("cafe");
}

void test_a_search_that_never_answers_has_failed() {
  f->wifi.silent = true;
  openWifiScreen();

  MemoryScreen::wait(21 * 1000);

  assertShows("Search failed, tap Refresh to try again");
}

void test_long_and_broken_names_fit_the_list_and_scroll() {
  f->wifi.networks = {{"\xff\xfe broken \xc3", -30, WifiSecurity::Password},
                      {"an exceedingly long name WWWWWWW", -40, WifiSecurity::Password}};
  for (int i = 0; i < 8; i++) {
    f->wifi.networks.push_back({"network " + std::to_string(i), -50 - i, WifiSecurity::Open});
  }
  openWifiScreen();

  assertShows("?? broken ?");
  assertHides("network 7");
  assertImage("wifi_long");

  for (int i = 0; i < 4; i++) MemoryScreen::drag(240, 260, 80);
  assertShows("network 7");
}

void test_the_password_is_hidden_until_asked_for() {
  openPassword(2);

  assertShows("Password for neighbour");
  assertShows("Password");
  assertShows("At least 8 characters");
  assertImage("password_empty");

  typePassword("letmein4");
  assertShows("********");
  assertHides("letmein4");
  assertImage("password_hidden");

  tapShow();
  assertShows("letmein4");
  assertImage("password_shown");

  tapShow();
  assertHides("letmein4");
}

// All 95 printable ASCII characters, each typed with its key and handed to the join.
void test_every_printable_ascii_character_can_be_typed() {
  f->wifi.answer = JoinResult::WrongPassword;
  openPassword(2);
  std::string all;
  for (char c = ' '; c <= '~'; c++) all += c;
  TEST_ASSERT_EQUAL(95, all.size());

  for (size_t from = 0; from < all.size(); from += 48) {
    const std::string part = all.substr(from, 48);
    typePassword(part);
    tapJoin();
    answer();
    TEST_ASSERT_EQUAL_STRING(part.c_str(), f->wifi.joins.back().second.c_str());
    tapClearPassword();
  }
}

void test_each_keyboard_page() {
  openPassword(2);
  assertImage("password_empty");
  tapKey(kShiftKey);
  assertImage("keyboard_capitals");
  tapKey(kPageKey);
  assertImage("keyboard_digits");
  tapKey(kShiftKey);
  assertImage("keyboard_symbols");
}

void test_joining_needs_8_characters_and_takes_63() {
  openPassword(2);
  typePassword("1234567");
  tapJoin();
  TEST_ASSERT_TRUE(f->wifi.joins.empty());

  typePassword(std::string(70, 'a'));
  tapShow();
  assertImage("password_long");
  tapJoin();

  TEST_ASSERT_EQUAL(63, f->wifi.joins.back().second.size());
}

void test_delete_and_clear_change_the_password() {
  openPassword(2);
  typePassword("abc");
  tapShow();

  tapKey(kEraseKey);
  assertShows("ab");
  tapClearPassword();
  assertShows("Password");
  assertHides("ab");
}

void test_says_that_it_is_joining() {
  openPassword(2);
  typePassword("letmein42");
  f->wifi.silent = true;

  tapJoin();

  assertShows("Joining neighbour\u2026");
  assertImage("joining");
  assertStored("home", "secret123");
  TEST_ASSERT_FALSE(f->setup->keepsNetwork());
}

void test_a_joined_network_is_saved_and_leads_back_to_the_settings() {
  openPassword(2);
  typePassword("letmein42");

  tapJoin();
  answer();

  assertStored("neighbour", "letmein42");
  TEST_ASSERT_EQUAL_STRING("de:09162:2", f->settings.load().boardSelection.stationId.c_str());
  TEST_ASSERT_EQUAL(1, f->settings.load().boardSelection.platforms.size());
  TEST_ASSERT_EQUAL_STRING("neighbour", f->wifi.current.c_str());
  assertShows("Settings");
  assertShows("neighbour");
  TEST_ASSERT_TRUE(f->setup->keepsNetwork());
}

void test_an_open_network_is_joined_without_a_password() {
  openWifiScreen();

  tapNetwork(1);
  answer();

  assertStored("cafe", "");
  assertShows("cafe");
}

void test_after_a_wrong_password_it_can_be_corrected() {
  openPassword(2);
  tapShow();
  typePassword("letmein43");

  tapJoin();
  answer();

  assertShows("Wrong password");
  assertShows("letmein43");
  assertImage("wrong_password");
  assertStored("home", "secret123");
  TEST_ASSERT_EQUAL_STRING("home", f->wifi.current.c_str());

  tapKey(kEraseKey);
  assertHides("Wrong password");
  typePassword("2");
  tapJoin();
  answer();
  assertStored("neighbour", "letmein42");
}

static void failToJoin(JoinResult result, const std::string& why, const char* image) {
  openPassword(2);
  typePassword("letmein42");
  f->wifi.answer = result;

  tapJoin();
  answer();

  assertShows(why);
  assertImage(image);
  TEST_ASSERT_EQUAL(1, f->wifi.joins.size());
  assertStored("home", "secret123");
  TEST_ASSERT_EQUAL_STRING("home", f->wifi.current.c_str());
}

void test_says_that_the_network_is_out_of_reach() {
  failToJoin(JoinResult::OutOfReach, "Network out of reach", "out_of_reach");
}

// Starts to join neighbour while every try fails for a reason that may pass.
static void joinThatKeepsFailing() {
  openPassword(2);
  typePassword("letmein42");
  f->wifi.answer = JoinResult::Failed;
  tapJoin();
  answer();
}

void test_a_try_that_failed_in_passing_is_made_again_after_a_pause() {
  joinThatKeepsFailing();
  assertShows("Joining neighbour\u2026");
  TEST_ASSERT_EQUAL(1, f->wifi.joins.size());

  MemoryScreen::wait(1200);
  TEST_ASSERT_EQUAL(2, f->wifi.joins.size());

  f->wifi.answer.reset();
  MemoryScreen::wait(1500);
  assertStored("neighbour", "letmein42");
}

void test_says_that_it_could_not_connect_once_the_tries_are_used_up() {
  joinThatKeepsFailing();

  MemoryScreen::wait(18 * 1000);
  assertShows("Joining neighbour\u2026");
  MemoryScreen::wait(3 * 1000);

  assertShows("Could not connect");
  assertImage("could_not_connect");
  TEST_ASSERT_GREATER_THAN(5, f->wifi.joins.size());
  TEST_ASSERT_LESS_THAN(21, f->wifi.joins.size());
  assertStored("home", "secret123");
  TEST_ASSERT_EQUAL_STRING("home", f->wifi.current.c_str());
}

void test_leaving_between_tries_goes_back_to_the_old_network() {
  joinThatKeepsFailing();

  tapBack();
  MemoryScreen::wait(5 * 1000);

  TEST_ASSERT_EQUAL(1, f->wifi.joins.size());
  TEST_ASSERT_EQUAL_STRING("home", f->wifi.current.c_str());
  assertShows("Password for neighbour");
}

void test_an_open_network_that_fails_says_so_above_the_list() {
  f->wifi.answer = JoinResult::OutOfReach;
  openWifiScreen();

  tapNetwork(1);
  answer();

  assertShows("Network out of reach");
  assertShows("neighbour");
  assertImage("wifi_open_failed");
  TEST_ASSERT_EQUAL_STRING("home", f->wifi.current.c_str());
}

void test_a_join_that_never_answers_ends_by_itself() {
  openPassword(2);
  typePassword("letmein42");
  f->wifi.silent = true;
  tapJoin();

  MemoryScreen::wait(21 * 1000);

  assertShows("Could not connect");
  TEST_ASSERT_EQUAL_STRING("home", f->wifi.current.c_str());
}

void test_leaving_while_joining_goes_back_to_the_old_network() {
  openPassword(2);
  typePassword("letmein42");
  f->wifi.silent = true;
  tapJoin();

  tapBack();

  TEST_ASSERT_EQUAL_STRING("home", f->wifi.current.c_str());
  assertShows("Password for neighbour");
  assertStored("home", "secret123");
  tapBack();
  tapBack();
  assertShows("Settings");
  TEST_ASSERT_TRUE(f->setup->keepsNetwork());
}

void test_a_network_that_cannot_be_saved_is_given_up() {
  openPassword(2);
  typePassword("letmein42");
  f->backend.broken = true;

  tapJoin();
  answer();

  assertShows("Could not save, WiFi is unchanged");
  assertImage("wifi_save_failed");
  assertStored("home", "secret123");
  TEST_ASSERT_EQUAL_STRING("home", f->wifi.current.c_str());
}

void test_a_network_picked_again_shows_no_password() {
  openPassword(2);
  tapShow();
  typePassword("letmein42");
  tapBack();

  tapNetwork(2);

  assertHides("letmein42");
  assertShows("Password");
  assertShows("Show");
  tapBack();
  tapNetwork(0);
  assertHides("secret123");
}

void test_two_minutes_on_a_password_return_to_the_board_and_the_old_network() {
  openPassword(2);
  typePassword("abc");
  f->wifi.current.clear();

  MemoryScreen::wait(121 * 1000);

  assertShows("Moosach");
  TEST_ASSERT_EQUAL_STRING("home", f->wifi.current.c_str());
}

// Nothing stored, as on a new Device.
static void startNewDevice(const Settings& stored = {}) {
  f.reset();
  f = std::make_unique<Fixture>(stored);
  MemoryScreen::wait(200);
}

// Whether this is still the first start, with its screen open, and whether a network is kept.
static void assertSetup(bool firstStart, bool keepsNetwork) {
  TEST_ASSERT_EQUAL(firstStart, f->setup->isFirstStart());
  TEST_ASSERT_EQUAL(firstStart, f->setup->isOpen());
  TEST_ASSERT_EQUAL(keepsNetwork, f->setup->keepsNetwork());
}

void test_a_first_start_leads_through_wifi_and_station_to_the_board() {
  startNewDevice();

  assertShows("WiFi");
  assertShows("home");
  assertHides("Joined");
  assertSetup(true, false);
  assertImage("first_wifi");

  tapNetwork(0);
  typePassword("secret123");
  tapJoin();
  answer();

  assertShows("Station name");
  assertStored("home", "secret123");
  TEST_ASSERT_TRUE(f->setup->keepsNetwork());

  search("mari", marienStations());
  tapRow(2);
  f->controller.tick();
  MemoryScreen::wait(50);

  TEST_ASSERT_EQUAL_STRING("de:09162:42", f->settings.load().boardSelection.stationId.c_str());
  assertShows("Moosach");
  assertSetup(false, true);
}

void test_a_first_start_neither_times_out_nor_leads_to_the_board() {
  startNewDevice();
  tapBack();  // there is no arrow here
  MemoryScreen::wait(121 * 1000);
  assertShows("WiFi");

  tapNetwork(1);
  answer();
  MemoryScreen::wait(121 * 1000);
  assertShows("Station name");

  tapBack();
  answer();
  assertShows("WiFi");
  assertShows("Joined");
  tapBack();
  assertShows("Station name");
}

void test_a_first_start_cut_after_wifi_continues_at_the_station() {
  startNewDevice({{}, "home", "secret123", {}, ""});

  assertShows("Station name");
  TEST_ASSERT_TRUE(f->setup->isFirstStart());
  TEST_ASSERT_TRUE(f->setup->keepsNetwork());
}

void test_a_first_start_that_cannot_save_stays_at_wifi() {
  startNewDevice();
  f->backend.broken = true;

  tapNetwork(1);
  answer();

  assertShows("Could not save, WiFi is unchanged");
  TEST_ASSERT_EQUAL_STRING("", f->wifi.current.c_str());
  TEST_ASSERT_FALSE(f->setup->keepsNetwork());
}

static std::vector<RouteDirection> marienDirections() {
  return {{"ddb:920S1: :H", "S1", "Leuchtenbergring"},
          {"ddb:920S1: :R", "S1", "Flughafen M\u00fcnchen"},
          {"ddb:920S2:A:H", "S2", "Erding"},
          {"ddb:920S2:A:R", "S2", "Petershausen"},
          {"swm:010U3:G:H", "U3", "F\u00fcrstenried West"},
          {"swm:010U3:G:R", "U3", "Moosach"},
          {"swm:010U6:G:H", "U6", "Klinikum Gro\u00dfhadern"},
          {"swm:010U6:G:R", "U6", "Garching-Forschungszentrum"}};
}

static const char* const kNoneChosen = "None chosen, so the board shows all";
static const char* const kOneChosen = "1 chosen, the board shows only that one";
static const char* const kTwoChosen = "2 chosen, the board shows only these";

// The third row of the settings, the rows of the list, and Save or Retry beside the title.
static void tapRouteSetting() { MemoryScreen::tap(240, 182); }
static void tapDirection(int index) { MemoryScreen::tap(240, 106 + 44 * index); }
static void tapSave() { MemoryScreen::tap(404, 26); }

static void openRouteDirections(std::vector<std::string> saved = {"ddb:920S1: :H"}) {
  Settings settings = storedSettings();
  settings.boardSelection.routeDirectionIds = std::move(saved);
  TEST_ASSERT_TRUE(f->settings.save(settings));
  f->lookups.directions = marienDirections();
  openSettings();
  tapRouteSetting();
}

static std::string savedRouteDirections() {
  std::string all;
  for (const std::string& id : f->settings.load().boardSelection.routeDirectionIds) {
    all += id + "|";
  }
  return all;
}

void test_saving_route_directions_keeps_the_saved_name() {
  pickKoenigsplatz();
  restart();
  f->lookups.directions = marienDirections();
  f->runner.holding = false;
  openSettings();
  tapRouteSetting();
  f->runner.holding = true;

  tapSave();
  f->controller.tick();

  assertShows("Loading departures");
  assertShows("K\u00f6nigsplatz");
}

void test_the_settings_say_how_many_route_directions_are_chosen() {
  openSettings();
  assertShows("Route Directions");
  assertShows("1 chosen");
  tapBack();

  Settings settings = storedSettings();
  settings.boardSelection.routeDirectionIds.clear();
  f->settings.save(settings);
  openSettings();

  assertShows("All");
}

void test_route_directions_are_listed_by_route_with_the_chosen_one_marked() {
  openRouteDirections();

  TEST_ASSERT_EQUAL_STRING("de:09162:2", f->lookups.askedFor.at(0).c_str());
  const std::string shown = joined();
  TEST_ASSERT_TRUE_MESSAGE(
      shown.find("|S1|Leuchtenbergring|S1|Flughafen M\u00fcnchen|S2|Erding|") != std::string::npos,
      shown.c_str());
  assertShows(kOneChosen);
  assertImage("routes");
  tapBack();
  assertShows("Settings");
}

void test_none_chosen_means_all_and_the_screen_says_so() {
  openRouteDirections({});

  assertShows(kNoneChosen);
  assertImage("routes_none");
}

void test_saving_changes_the_board_at_once_and_nothing_else() {
  openRouteDirections();
  const int fetches = f->provider.fetches;

  tapDirection(4);
  assertShows(kTwoChosen);
  assertImage("routes_two");
  tapSave();
  f->controller.tick();
  MemoryScreen::wait(50);

  TEST_ASSERT_EQUAL_STRING("ddb:920S1: :H|swm:010U3:G:H|", savedRouteDirections().c_str());
  const Settings saved = f->settings.load();
  TEST_ASSERT_EQUAL_STRING("de:09162:2", saved.boardSelection.stationId.c_str());
  TEST_ASSERT_EQUAL_STRING("1", saved.boardSelection.platforms.at(0).c_str());
  assertStored("home", "secret123");
  TEST_ASSERT_EQUAL(2, f->provider.selections.at(0).routeDirectionIds.size());
  TEST_ASSERT_EQUAL(fetches + 1, f->provider.fetches);
  assertHides("Settings");
  assertShows("Moosach");
  openSettings();
  assertShows("2 chosen");
}

void test_unchoosing_the_last_one_saves_all() {
  openRouteDirections();

  tapDirection(0);
  assertShows(kNoneChosen);
  tapSave();

  TEST_ASSERT_EQUAL_STRING("", savedRouteDirections().c_str());
  TEST_ASSERT_TRUE(f->provider.selections.at(0).routeDirectionIds.empty());
}

void test_a_saved_id_with_a_timetable_year_is_the_same_route_direction() {
  openRouteDirections({"ddb:920S1: :H:j26"});

  assertShows(kOneChosen);
  assertHides("Save removes it.");
  tapSave();

  TEST_ASSERT_EQUAL_STRING("ddb:920S1: :H|", savedRouteDirections().c_str());
}

void test_a_chosen_route_direction_that_mvv_no_longer_lists_is_told_and_removed() {
  openRouteDirections({"swm:099X9:G:H", "ddb:920S1: :H"});

  assertShows("MVV no longer lists 1 of those you chose.");
  assertShows("Save removes it.");
  assertShows(kOneChosen);
  assertImage("routes_gone");
  tapBack();
  TEST_ASSERT_EQUAL_STRING("swm:099X9:G:H|ddb:920S1: :H|", savedRouteDirections().c_str());

  tapRouteSetting();
  tapSave();
  TEST_ASSERT_EQUAL_STRING("ddb:920S1: :H|", savedRouteDirections().c_str());
}

void test_when_mvv_lists_none_of_the_chosen_saving_shows_all() {
  openRouteDirections({"swm:099X9:G:H", "swm:099X8:G:H"});

  assertShows("MVV no longer lists 2 of those you chose.");
  assertShows("Save removes them.");
  assertShows(kNoneChosen);
  tapSave();

  TEST_ASSERT_EQUAL_STRING("", savedRouteDirections().c_str());
}

void test_says_that_it_is_loading_route_directions() {
  f->runner.holding = true;
  openRouteDirections();

  assertShows("Loading Route Directions\u2026");
  assertHides("Save");
  assertImage("routes_loading");
}

void test_without_a_connection_retry_tries_again() {
  openSettings();
  f->lookups.directions = FetchError{"offline"};
  tapRouteSetting();

  assertShows("No connection, tap Retry to try again");
  assertHides("Save");
  assertImage("routes_no_connection");
  TEST_ASSERT_EQUAL_STRING("offline", loggedError().c_str());

  f->lookups.directions = marienDirections();
  tapSave();
  assertShows("Leuchtenbergring");
  assertShows("Save");
}

void test_says_that_the_station_has_no_route_directions() {
  openSettings();
  tapRouteSetting();

  assertShows("No Route Directions at this Station");
  assertHides("Save");
  assertImage("routes_empty");
}

void test_leaving_route_directions_changes_nothing() {
  openRouteDirections();
  tapDirection(1);
  tapBack();
  assertShows("1 chosen");

  tapRouteSetting();
  assertShows(kOneChosen);
  tapDirection(1);
  MemoryScreen::wait(121 * 1000);

  assertShows("Moosach");
  assertHides("Route Directions");
  TEST_ASSERT_EQUAL_STRING("ddb:920S1: :H|", savedRouteDirections().c_str());
  TEST_ASSERT_TRUE(f->provider.selections.empty());
}

void test_route_directions_arriving_after_leaving_change_nothing() {
  f->runner.holding = true;
  openRouteDirections();
  f->runner.start();
  tapBack();
  tapStationSetting();

  f->runner.applyNewest();

  assertShows("Station name");
  assertHides("Leuchtenbergring");
}

void test_route_directions_of_the_station_left_behind_are_never_shown() {
  f->runner.holding = true;
  openRouteDirections();
  f->runner.start();  // asked for Marienplatz, the answer is still on the way
  tapBack();
  Settings settings = storedSettings();
  settings.boardSelection = {"de:09162:6", {}, {}};
  f->settings.save(settings);
  tapRouteSetting();

  f->runner.applyNewest();

  assertShows("Loading Route Directions\u2026");
  assertHides("Leuchtenbergring");
  f->runner.start();
  TEST_ASSERT_EQUAL_STRING("de:09162:6", f->lookups.askedFor.at(1).c_str());
}

void test_route_directions_that_cannot_be_saved_say_so() {
  openRouteDirections();
  f->backend.broken = true;
  tapDirection(1);

  tapSave();

  assertShows("Could not save, the choice is unchanged");
  assertImage("routes_save_failed");
  TEST_ASSERT_EQUAL_STRING("ddb:920S1: :H|", savedRouteDirections().c_str());
  TEST_ASSERT_TRUE(f->provider.selections.empty());
  f->backend.broken = false;
  tapSave();
  TEST_ASSERT_EQUAL_STRING("ddb:920S1: :H|ddb:920S1: :R|", savedRouteDirections().c_str());
}

void test_a_long_list_scrolls_without_choosing_and_shortens_long_names() {
  openRouteDirections({});
  f->lookups.directions = std::vector<RouteDirection>{};
  std::vector<RouteDirection> many{
      {"mvv:1", "SEV RB13", "Taufkirchen, Lilienthalstra\u00dfe \u00fcber Unterhaching Bahnhof"}};
  for (int i = 2; i <= 38; i++) {
    many.push_back({"mvv:" + std::to_string(i), "X200", "Stop " + std::to_string(i)});
  }
  tapBack();
  f->lookups.directions = many;
  tapRouteSetting();
  assertHides("Stop 38");
  assertImage("routes_long");

  for (int i = 0; i < 25; i++) MemoryScreen::drag(240, 290, 100);

  assertShows("Stop 38");
  assertShows(kNoneChosen);
  assertImage("routes_end");
  tapDirection(4);
  assertShows(kOneChosen);
}

static void tapPlatformSetting() { MemoryScreen::tap(240, 234); }

// The rows below the two lines that say which Platforms are listed.
static void tapPlatform(int index) { MemoryScreen::tap(240, 160 + 44 * index); }

static void openPlatforms(std::vector<std::string> saved = {"2"},
                          std::vector<std::string> routeDirections = {}) {
  Settings settings = storedSettings();
  settings.boardSelection.routeDirectionIds = std::move(routeDirections);
  settings.boardSelection.platforms = std::move(saved);
  TEST_ASSERT_TRUE(f->settings.save(settings));
  openSettings();
  tapPlatformSetting();
}

static StationPlatforms someDue() { return {{"U-Bahn Gleis 1", "10", "Pos. 3", "2", "1"}, false}; }

static std::string savedPlatforms() {
  std::string all;
  for (const std::string& name : f->settings.load().boardSelection.platforms) all += name + "|";
  return all;
}

static const char* const kDueSoon = "From the next departures at this Station.";
static const char* const kDueOfYours = "From your Route Directions' next departures.";
static const char* const kMissing = "Missing one? Look again when it is in use.";
static const char* const kHidesUnnamed = "Choosing hides departures without a Platform.";

void test_the_settings_say_how_many_platforms_are_chosen() {
  openSettings();
  assertShows("Platforms");
  assertShows("1 chosen");
  tapBack();

  Settings settings = storedSettings();
  settings.boardSelection.platforms.clear();
  f->settings.save(settings);
  openSettings();

  assertShows("All");
  assertImage("settings_no_platforms");
}

void test_platforms_are_listed_in_order_with_the_chosen_one_marked() {
  f->lookups.due = someDue();

  openPlatforms();

  TEST_ASSERT_EQUAL_STRING("de:09162:2", f->lookups.askedPlatformsFor.at(0).stationId.c_str());
  const std::string shown = joined();
  TEST_ASSERT_TRUE_MESSAGE(shown.find("|1|2|10|Pos. 3|U-Bahn Gleis 1|") != std::string::npos,
                           shown.c_str());
  assertShows(kOneChosen);
  assertShows(kDueSoon);
  assertShows(kMissing);
  assertHides(kHidesUnnamed);
  assertHides("No departure soon");
  assertImage("platforms");
}

void test_no_platform_chosen_means_all() {
  f->lookups.due = someDue();

  openPlatforms({});

  assertShows(kNoneChosen);
  assertImage("platforms_none_chosen");
}

void test_a_chosen_platform_without_a_departure_soon_stays_listed_and_saved() {
  f->lookups.due = StationPlatforms{{"1", "2"}, true};

  openPlatforms({"Pos. 3", "2"}, {"swm:010U3:G:H"});

  TEST_ASSERT_EQUAL_STRING("swm:010U3:G:H",
                           f->lookups.askedPlatformsFor.at(0).routeDirectionIds.at(0).c_str());
  assertShows("Pos. 3");
  assertShows("No departure soon");
  assertShows(kDueOfYours);
  assertShows(kTwoChosen);
  assertImage("platforms_unseen");
  MemoryScreen::wait(50);
  tapSave();
  TEST_ASSERT_EQUAL_STRING("2|Pos. 3|", savedPlatforms().c_str());
}

void test_saving_platforms_changes_the_board_at_once_and_nothing_else() {
  f->lookups.due = StationPlatforms{{"1", "2"}, false};
  f->provider.more = {
      {"S1", "Freising", "2", NOW + 300, ScheduleRelationship::NoData, std::nullopt}};
  openPlatforms({}, {"swm:010U3:G:H"});
  const int fetches = f->provider.fetches;

  tapPlatform(1);
  tapSave();
  f->controller.tick();
  MemoryScreen::wait(50);

  TEST_ASSERT_EQUAL_STRING("2|", savedPlatforms().c_str());
  const Settings saved = f->settings.load();
  TEST_ASSERT_EQUAL_STRING("de:09162:2", saved.boardSelection.stationId.c_str());
  TEST_ASSERT_EQUAL_STRING("swm:010U3:G:H", saved.boardSelection.routeDirectionIds.at(0).c_str());
  assertStored("home", "secret123");
  TEST_ASSERT_EQUAL(fetches + 1, f->provider.fetches);
  assertShows("Freising");
  assertHides("Moosach");
}

void test_says_that_there_are_no_platforms_to_choose() {
  f->lookups.due = StationPlatforms{{}, true};

  openPlatforms({});

  assertShows("No Platforms to choose right now");
  assertShows(kDueSoon);
  assertShows(kMissing);
  assertHides("Save");
  assertImage("platforms_empty");
}

void test_says_that_it_is_loading_platforms() {
  f->runner.holding = true;

  openPlatforms();

  assertShows("Loading Platforms\u2026");
  assertHides("Save");
  assertImage("platforms_loading");
}

void test_platforms_without_a_connection_can_be_tried_again() {
  f->lookups.due = FetchError{"offline"};
  openPlatforms();

  assertShows("No connection, tap Retry to try again");
  assertImage("platforms_no_connection");
  TEST_ASSERT_EQUAL_STRING("offline", loggedError().c_str());

  f->lookups.due = someDue();
  tapSave();
  assertShows("Pos. 3");
}

void test_leaving_platforms_changes_nothing() {
  f->lookups.due = someDue();
  openPlatforms();
  tapPlatform(0);
  tapBack();
  tapPlatformSetting();
  assertShows(kOneChosen);
  tapPlatform(0);
  MemoryScreen::wait(121 * 1000);

  assertHides("Platforms");
  TEST_ASSERT_EQUAL_STRING("2|", savedPlatforms().c_str());
  TEST_ASSERT_TRUE(f->provider.selections.empty());
}

void test_platforms_that_cannot_be_saved_say_so() {
  f->lookups.due = someDue();
  openPlatforms();
  f->backend.broken = true;
  tapPlatform(0);

  tapSave();

  assertShows("Could not save, the choice is unchanged");
  assertImage("platforms_save_failed");
  TEST_ASSERT_EQUAL_STRING("2|", savedPlatforms().c_str());
  TEST_ASSERT_TRUE(f->provider.selections.empty());
}

void test_many_platforms_with_long_names_scroll() {
  StationPlatforms many{{"Bstg. 1 am Zentralen Omnibusbahnhof vor dem Haupteingang West"}, true};
  for (int i = 1; i <= 20; i++) many.names.push_back("Pos. " + std::to_string(i));
  f->lookups.due = many;
  openPlatforms({});
  assertHides("Pos. 20");
  assertImage("platforms_long");

  for (int i = 0; i < 10; i++) MemoryScreen::drag(240, 290, 100);

  assertShows("Pos. 20");
  assertShows(kNoneChosen);
  assertImage("platforms_end");
}

int main() {
  // Munich time, spelt out in the rule so that macOS and Linux agree.
  setenv("TZ", kMunichTimeZone, 1);
  tzset();
  UNITY_BEGIN();
  RUN_TEST(test_a_tap_shows_the_settings_button_for_a_few_seconds);
  RUN_TEST(test_settings_list_shows_the_current_station_and_goes_back);
  RUN_TEST(test_the_board_keeps_updating_behind);
  RUN_TEST(test_station_screen_asks_for_three_letters);
  RUN_TEST(test_searches_once_after_a_pause_in_typing);
  RUN_TEST(test_shows_the_stations_found);
  RUN_TEST(test_long_names_are_shortened_and_twenty_results_scroll);
  RUN_TEST(test_says_that_it_is_searching);
  RUN_TEST(test_says_that_nothing_was_found);
  RUN_TEST(test_says_that_there_is_no_connection_and_typing_tries_again);
  RUN_TEST(test_clear_and_delete_change_the_text);
  RUN_TEST(test_a_search_that_has_not_started_is_dropped);
  RUN_TEST(test_an_older_answer_never_replaces_a_newer_one);
  RUN_TEST(test_an_answer_after_leaving_the_screen_never_appears);
  RUN_TEST(test_picking_a_station_saves_it_and_shows_its_board);
  RUN_TEST(test_the_picked_station_is_named_before_and_without_its_board);
  RUN_TEST(test_the_station_stays_named_when_an_old_board_runs_out);
  RUN_TEST(test_the_picked_name_is_the_headers_after_a_restart);
  RUN_TEST(test_the_picked_name_shows_without_a_connection);
  RUN_TEST(test_an_old_stations_board_does_not_bring_back_its_name);
  RUN_TEST(test_saving_route_directions_keeps_the_saved_name);
  RUN_TEST(test_a_failed_save_says_so_and_keeps_the_old_station);
  RUN_TEST(test_two_minutes_without_a_touch_return_to_the_board);
  RUN_TEST(test_long_names_fit_the_settings_list_and_the_text_field);
  RUN_TEST(test_tells_whether_a_setup_screen_is_open);
  RUN_TEST(test_a_failed_search_is_handed_over_once_for_the_log);
  RUN_TEST(test_a_failed_search_that_is_no_longer_wanted_is_still_logged);
  RUN_TEST(test_settings_name_the_network);
  RUN_TEST(test_networks_are_listed_with_the_joined_one_and_what_each_needs);
  RUN_TEST(test_says_that_it_is_searching_for_networks);
  RUN_TEST(test_refresh_searches_again);
  RUN_TEST(test_says_that_no_network_was_found);
  RUN_TEST(test_says_that_the_search_failed);
  RUN_TEST(test_a_search_that_never_answers_has_failed);
  RUN_TEST(test_long_and_broken_names_fit_the_list_and_scroll);
  RUN_TEST(test_the_password_is_hidden_until_asked_for);
  RUN_TEST(test_every_printable_ascii_character_can_be_typed);
  RUN_TEST(test_each_keyboard_page);
  RUN_TEST(test_joining_needs_8_characters_and_takes_63);
  RUN_TEST(test_delete_and_clear_change_the_password);
  RUN_TEST(test_says_that_it_is_joining);
  RUN_TEST(test_a_joined_network_is_saved_and_leads_back_to_the_settings);
  RUN_TEST(test_an_open_network_is_joined_without_a_password);
  RUN_TEST(test_after_a_wrong_password_it_can_be_corrected);
  RUN_TEST(test_says_that_the_network_is_out_of_reach);
  RUN_TEST(test_a_try_that_failed_in_passing_is_made_again_after_a_pause);
  RUN_TEST(test_says_that_it_could_not_connect_once_the_tries_are_used_up);
  RUN_TEST(test_leaving_between_tries_goes_back_to_the_old_network);
  RUN_TEST(test_an_open_network_that_fails_says_so_above_the_list);
  RUN_TEST(test_a_join_that_never_answers_ends_by_itself);
  RUN_TEST(test_leaving_while_joining_goes_back_to_the_old_network);
  RUN_TEST(test_a_network_that_cannot_be_saved_is_given_up);
  RUN_TEST(test_a_network_picked_again_shows_no_password);
  RUN_TEST(test_two_minutes_on_a_password_return_to_the_board_and_the_old_network);
  RUN_TEST(test_settings_name_the_version);
  RUN_TEST(test_check_says_that_it_is_checking_and_then_that_it_is_up_to_date);
  RUN_TEST(test_check_says_that_nothing_is_published);
  RUN_TEST(test_check_installs_a_newer_version);
  RUN_TEST(test_no_restart_while_another_setup_screen_is_open);
  RUN_TEST(test_check_says_why_it_failed);
  RUN_TEST(test_check_says_why_it_did_not_install);
  RUN_TEST(test_a_version_on_trial_is_named_until_it_is_kept);
  RUN_TEST(test_an_undone_version_is_installed_only_by_hand);
  RUN_TEST(test_development_builds_and_builds_without_a_key_say_that_they_do_not_update);
  RUN_TEST(test_a_first_start_leads_through_wifi_and_station_to_the_board);
  RUN_TEST(test_a_first_start_neither_times_out_nor_leads_to_the_board);
  RUN_TEST(test_a_first_start_cut_after_wifi_continues_at_the_station);
  RUN_TEST(test_a_first_start_that_cannot_save_stays_at_wifi);
  RUN_TEST(test_the_settings_say_how_many_route_directions_are_chosen);
  RUN_TEST(test_route_directions_are_listed_by_route_with_the_chosen_one_marked);
  RUN_TEST(test_none_chosen_means_all_and_the_screen_says_so);
  RUN_TEST(test_saving_changes_the_board_at_once_and_nothing_else);
  RUN_TEST(test_unchoosing_the_last_one_saves_all);
  RUN_TEST(test_a_saved_id_with_a_timetable_year_is_the_same_route_direction);
  RUN_TEST(test_a_chosen_route_direction_that_mvv_no_longer_lists_is_told_and_removed);
  RUN_TEST(test_when_mvv_lists_none_of_the_chosen_saving_shows_all);
  RUN_TEST(test_says_that_it_is_loading_route_directions);
  RUN_TEST(test_without_a_connection_retry_tries_again);
  RUN_TEST(test_says_that_the_station_has_no_route_directions);
  RUN_TEST(test_leaving_route_directions_changes_nothing);
  RUN_TEST(test_route_directions_arriving_after_leaving_change_nothing);
  RUN_TEST(test_route_directions_of_the_station_left_behind_are_never_shown);
  RUN_TEST(test_route_directions_that_cannot_be_saved_say_so);
  RUN_TEST(test_a_long_list_scrolls_without_choosing_and_shortens_long_names);
  RUN_TEST(test_the_settings_say_how_many_platforms_are_chosen);
  RUN_TEST(test_platforms_are_listed_in_order_with_the_chosen_one_marked);
  RUN_TEST(test_no_platform_chosen_means_all);
  RUN_TEST(test_a_chosen_platform_without_a_departure_soon_stays_listed_and_saved);
  RUN_TEST(test_saving_platforms_changes_the_board_at_once_and_nothing_else);
  RUN_TEST(test_says_that_there_are_no_platforms_to_choose);
  RUN_TEST(test_says_that_it_is_loading_platforms);
  RUN_TEST(test_platforms_without_a_connection_can_be_tried_again);
  RUN_TEST(test_leaving_platforms_changes_nothing);
  RUN_TEST(test_platforms_that_cannot_be_saved_say_so);
  RUN_TEST(test_many_platforms_with_long_names_scroll);
  return UNITY_END();
}
