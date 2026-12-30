#include <unity.h>

#include <algorithm>
#include <cstdlib>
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

  FetchResult fetch() override {
    if (offline) return FetchError{"offline"};
    const Departure departure{"U3",        "Moosach", "1", NOW + 120, ScheduleRelationship::NoData,
                              std::nullopt};
    return DepartureBoard{station, NOW, {departure}};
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
  return {{"de:09162:2", {"ddb:920S1: :H"}, {"1"}}, "home", "secret123"};
}

// Everything one test uses, made anew for each.
struct Fixture {
  MemoryScreen screen;
  FakeProvider provider;
  FakeClock clock;
  FakeLookups lookups;
  FakeBackend backend;
  FakeRunner runner;
  SettingsStore settings{backend, storedSettings()};
  TouchscreenBoardView view;
  BoardController controller{provider, view, clock, runner,
                             storedSettings().boardSelection.platforms};
  SetupScreens setup{lookups, runner, settings, controller, view};
};

static std::unique_ptr<Fixture> f;

void setUp() {
  f = std::make_unique<Fixture>();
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
static void tapStationSetting() { MemoryScreen::tap(240, 78); }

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

static void assertOpen(bool expected) { TEST_ASSERT_EQUAL(expected, f->setup.isOpen()); }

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
  const std::optional<FetchError> error = f->setup.takeError();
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
  RUN_TEST(test_a_failed_save_says_so_and_keeps_the_old_station);
  RUN_TEST(test_two_minutes_without_a_touch_return_to_the_board);
  RUN_TEST(test_long_names_fit_the_settings_list_and_the_text_field);
  RUN_TEST(test_tells_whether_a_setup_screen_is_open);
  RUN_TEST(test_a_failed_search_is_handed_over_once_for_the_log);
  RUN_TEST(test_a_failed_search_that_is_no_longer_wanted_is_still_logged);
  return UNITY_END();
}
