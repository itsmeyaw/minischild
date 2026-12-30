#include <unity.h>

#include <cstdlib>
#include <ctime>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../immediate_runner.h"
#include "board/board_controller.h"
#include "provider/mvv/departure_parser.h"
#include "simulator/memory_screen.h"
#include "view/touchscreen/touchscreen_board_view.h"

// Tue 29 Dec 2026, 14:32:00 in Munich
static const time_t NOW = 1798551120;

class FakeProvider : public DepartureProvider {
 public:
  FetchResult result = FetchError{"offline"};

  FetchResult fetch() override { return result; }
  void select(const BoardSelection& /*selection*/) override {}
};

class FakeClock : public Clock {
 public:
  time_t current = NOW;

  time_t now() override { return current; }
};

// Everything one test draws with, made anew for each.
struct Fixture {
  MemoryScreen screen;
  FakeProvider provider;
  FakeClock clock;
  ImmediateRunner runner;
  TouchscreenBoardView view;
};

static std::unique_ptr<Fixture> f;

void setUp() { f = std::make_unique<Fixture>(); }

void tearDown() { f.reset(); }

static Departure due(const char* route, const char* headsign, int minutes, int delaySeconds = 0) {
  const time_t at = NOW + minutes * 60;
  return Departure{route,
                   headsign,
                   "1",
                   at - delaySeconds,
                   ScheduleRelationship::Scheduled,
                   StopTimeEvent{at, delaySeconds}};
}

static Departure scheduledOnly(const char* route, const char* headsign, int minutes) {
  return Departure{route,       headsign, "1", NOW + minutes * 60, ScheduleRelationship::NoData,
                   std::nullopt};
}

static Departure canceled(const char* route, const char* headsign, int minutes) {
  return Departure{route,       headsign, "1", NOW + minutes * 60, ScheduleRelationship::Skipped,
                   std::nullopt};
}

// The six Departures of the approved design.
static std::vector<Departure> designDepartures() {
  return {due("U3", "Moosach", 2),
          due("S1", "Flughafen/Freising", 4, 3 * 60),
          due("U6", "Garching-Forschungszentrum", 6),
          canceled("S8", "Herrsching", 9),
          due("U3", "F\u00fcrstenried West", 9),
          due("19", "Pasing Bf", 12)};
}

static void show(std::vector<Departure> departures, const char* station = "Marienplatz") {
  f->provider.result = DepartureBoard{station, f->clock.current, std::move(departures)};
  BoardController(f->provider, f->view, f->clock, f->runner, {}).tick();
}

static void assertTexts(const std::vector<std::string>& expected) {
  const std::vector<std::string> actual = MemoryScreen::texts();
  std::string joined;
  std::string wanted;
  for (const std::string& text : actual) joined += text + "|";
  for (const std::string& text : expected) wanted += text + "|";
  TEST_ASSERT_EQUAL_STRING(wanted.c_str(), joined.c_str());
}

static void assertImage(const char* name) {
  TEST_ASSERT_TRUE_MESSAGE(
      MemoryScreen::matches(std::string("test_screen_board/reference/") + name + ".png"), name);
}

void test_departures_count_down_as_in_the_design() {
  show(designDepartures());

  assertTexts({"14:32",
               "Tue 29 Dec",
               "Marienplatz",  //
               "U3",
               "min",
               "2",
               "Moosach",  //
               "S1",
               "min",
               "4",
               "+3",
               "Flughafen/Freising",  //
               "U6",
               "min",
               "6",
               "Garching-Forschungszentrum",  //
               "S8",
               "Canceled",
               "14:41",
               "Herrsching",  //
               "U3",
               "min",
               "9",
               "F\u00fcrstenried West",  //
               "19",
               "min",
               "12",
               "Pasing Bf"});
  assertImage("normal");
}

void test_departure_in_the_current_minute_shows_now() {
  show({due("U3", "Moosach", 0)});

  assertTexts({"14:32", "Tue 29 Dec", "Marienplatz", "U3", "now", "Moosach"});
  assertImage("now");
}

void test_delay_shows_whole_minutes_late_or_early() {
  show({due("U3", "Moosach", 2, 59), due("S1", "Holzkirchen", 4, -59), due("S2", "Erding", 5, -60),
        due("S4", "Geltendorf", 7, 12 * 60)});

  assertTexts({"14:32", "Tue 29 Dec", "Marienplatz",                           //
               "U3",    "min",        "2",           "Moosach",                //
               "S1",    "min",        "4",           "Holzkirchen",            //
               "S2",    "min",        "5",           "\u22121",     "Erding",  //
               "S4",    "min",        "7",           "+12",         "Geltendorf"});
  assertImage("delay");
}

void test_canceled_departure_shows_its_time_and_canceled() {
  show({canceled("S8", "Herrsching", 9), due("U3", "Moosach", 11)});

  assertTexts({"14:32", "Tue 29 Dec", "Marienplatz",  //
               "S8", "Canceled", "14:41", "Herrsching", "U3", "min", "11", "Moosach"});
  assertImage("canceled");
}

void test_no_data_looks_like_a_departure_without_delay() {
  show({scheduledOnly("U3", "Moosach", 2), scheduledOnly("19", "Pasing Bf", 12)});

  assertTexts({"14:32", "Tue 29 Dec", "Marienplatz",  //
               "U3", "min", "2", "Moosach", "19", "min", "12", "Pasing Bf"});
  assertImage("no_data");
}

void test_no_departures_says_so() {
  show({});

  assertTexts({"14:32", "Tue 29 Dec", "Marienplatz", "No upcoming departures"});
  assertImage("no_departures");
}

// Only with settings saved before the name was: a Station picked now always brings its own.
void test_without_any_name_the_header_shows_the_date_and_time_alone() {
  show({}, "");

  assertTexts({"14:32", "Tue 29 Dec", "No upcoming departures"});
}

void test_departures_on_other_platforms_only_say_that_the_platforms_are_why() {
  Departure other = due("U3", "Moosach", 2);
  other.platformCode = "2";
  f->provider.result = DepartureBoard{"Marienplatz", f->clock.current, {other}};
  BoardController controller(f->provider, f->view, f->clock, f->runner, {"1"});

  controller.tick();

  assertTexts({"14:32", "Tue 29 Dec", "Marienplatz", "No upcoming departures on your Platforms"});
  assertImage("other_platforms");
}

void test_old_data_shows_clock_times_and_the_last_update() {
  f->clock.current = NOW - 11 * 60;
  f->provider.result = DepartureBoard{"Marienplatz", f->clock.current, designDepartures()};
  BoardController controller(f->provider, f->view, f->clock, f->runner, {});
  controller.tick();

  f->clock.current = NOW;
  f->provider.result = FetchError{"offline"};
  controller.tick();

  assertTexts({"14:32",
               "Tue 29 Dec",
               "Marienplatz",  //
               "U3",
               "14:34",
               "Moosach",  //
               "S1",
               "14:36",
               "+3",
               "Flughafen/Freising",  //
               "U6",
               "14:38",
               "Garching-Forschungszentrum",  //
               "S8",
               "Canceled",
               "14:41",
               "Herrsching",  //
               "U3",
               "14:41",
               "F\u00fcrstenried West",  //
               "19",
               "14:44",
               "Pasing Bf",  //
               "No connection, last updated 14:21"});
  assertImage("old_data");
}

void test_no_connection_says_the_device_keeps_trying() {
  BoardController(f->provider, f->view, f->clock, f->runner, {}).tick();

  assertTexts({"14:32", "Tue 29 Dec", "No connection, still trying"});
  assertImage("no_connection");
}

// Before the clock is set there is no time to show.
void test_starting_says_it_is_connecting_and_shows_no_time() {
  f->view.renderStarting();

  assertTexts({"Connecting"});
  assertImage("starting");
}

void test_loading_shows_the_header_and_says_so() {
  f->view.renderLoading(NOW);

  assertTexts({"14:32", "Tue 29 Dec", "Loading departures"});
  assertImage("loading");
}

void test_long_headsign_is_shortened_before_delay_and_minutes() {
  show({due("U6", "Garching-Forschungszentrum", 125, 13 * 60),
        due("N272", "M\u00fcnchen Flughafen Terminal", 14), due("X200", "Ostbahnhof", 15),
        due("SEV", "Bahnhof Deisenhofen S\u00fcd (Ersatzverkehr)", 16),
        canceled("S1", "Freising / Flughafen M\u00fcnchen Terminal", 17)},
       "M\u00fcnchen, Harthof Gemeindezentrum Nord");

  assertTexts({"14:32",
               "Tue 29 Dec",
               "M\u00fcnchen, Harthof Gem\u2026",  //
               "N272",
               "min",
               "14",
               "M\u00fcnchen Flughafen Terminal",  //
               "X200",
               "min",
               "15",
               "Ostbahnhof",  //
               "SEV",
               "min",
               "16",
               "Bahnhof Deisenhofen S\u00fcd (E\u2026",  //
               "S1",
               "Canceled",
               "14:49",
               "Freising / Flughafe\u2026",  //
               "U6",
               "min",
               "125",
               "+13",
               "Garching-Forschungs\u2026"});
  assertImage("long_headsign");
}

void test_long_route_name_is_shortened_and_leaves_room_for_the_headsign() {
  show({due("Sonderbus Oktoberfest", "Theresienwiese", 12, 3 * 60), due("LH-Bus", "Flughafen", 14),
        due("SEV RB13", "Aichach", 15)});

  assertTexts({"14:32", "Tue 29 Dec", "Marienplatz",  //
               "Sonderbus O\u2026", "min", "12", "+3", "Theresienwiese", "LH-Bus", "min", "14",
               "Flughafen", "SEV RB13", "min", "15", "Aichach"});
  assertImage("long_route");
}

// MVV's answer whose soonest Departure names the Station first, the next one second.
static FetchResult answerNaming(const std::string& first, const std::string& second) {
  const auto departure = [](const std::string& station, const char* time) {
    return R"({"station":{"name":")" + station + R"("},"departureDate":"20261229",)" +
           R"("departurePlanned":")" + time + R"("})";
  };
  return parseMvvDepartures(
      R"({"departures":[)" + departure(first, "14:34") + "," + departure(second, "14:40") + "]}",
      NOW);
}

// The names that show, fetch after fetch, while MVV changes which of two comes first.
static void assertHeaderStays(const std::string& saved, const std::string& first,
                              const std::string& second, const std::string& shown) {
  f->view.setStationName(saved);
  BoardController controller(f->provider, f->view, f->clock, f->runner, {});
  for (const auto& [soonest, next] : {std::pair{first, second}, std::pair{second, first}}) {
    f->provider.result = answerNaming(soonest, next);
    f->clock.current += 60;
    controller.tick();
    TEST_ASSERT_EQUAL_STRING(shown.c_str(), MemoryScreen::texts().at(2).c_str());
  }
}

void test_the_header_keeps_the_saved_name_whichever_departure_comes_first() {
  assertHeaderStays("Moosach", "Moosach", "Moosach Bahnhof", "Moosach");
  assertHeaderStays("Moosach", "Moosach Bahnhof", "Moosach", "Moosach");
}

void test_without_a_saved_name_the_header_keeps_the_first_it_got() {
  assertHeaderStays("", "Moosach", "Moosach Bahnhof", "Moosach");
  assertHeaderStays("", "Moosach Bahnhof", "Moosach", "Moosach Bahnhof");
}

void test_a_change_of_colours_keeps_the_name_a_board_was_shown_with() {
  show(designDepartures());

  f->view.setStationName("Moosach");
  f->view.setNight(true);

  TEST_ASSERT_EQUAL_STRING("Marienplatz", MemoryScreen::texts().at(2).c_str());
}

void test_umlauts_sharp_s_and_accents_show() {
  show(
      {due("U3", "F\u00fcrstenried \u00d6stlich \u00c4u\u00dfere", 2),
       due("19", "Gr\u00f6benzell Stra\u00dfe", 3), due("S7", "Wolfratsh\u00e4user Stra\u00dfe", 4),
       due("100", "Caf\u00e9 Ren\u00e9 \u00e0 \u00e7a", 5),
       due("X30", "\u010cesk\u00fd Krumlov \u0141\u00f3d\u017a", 6)},
      "K\u00f6nigsplatz");

  assertImage("umlauts");
}

int main() {
  // Munich time, spelt out in the rule so that macOS and Linux agree.
  setenv("TZ", kMunichTimeZone, 1);
  tzset();
  UNITY_BEGIN();
  RUN_TEST(test_departures_count_down_as_in_the_design);
  RUN_TEST(test_departure_in_the_current_minute_shows_now);
  RUN_TEST(test_delay_shows_whole_minutes_late_or_early);
  RUN_TEST(test_canceled_departure_shows_its_time_and_canceled);
  RUN_TEST(test_no_data_looks_like_a_departure_without_delay);
  RUN_TEST(test_no_departures_says_so);
  RUN_TEST(test_without_any_name_the_header_shows_the_date_and_time_alone);
  RUN_TEST(test_departures_on_other_platforms_only_say_that_the_platforms_are_why);
  RUN_TEST(test_old_data_shows_clock_times_and_the_last_update);
  RUN_TEST(test_no_connection_says_the_device_keeps_trying);
  RUN_TEST(test_starting_says_it_is_connecting_and_shows_no_time);
  RUN_TEST(test_loading_shows_the_header_and_says_so);
  RUN_TEST(test_long_headsign_is_shortened_before_delay_and_minutes);
  RUN_TEST(test_long_route_name_is_shortened_and_leaves_room_for_the_headsign);
  RUN_TEST(test_the_header_keeps_the_saved_name_whichever_departure_comes_first);
  RUN_TEST(test_without_a_saved_name_the_header_keeps_the_first_it_got);
  RUN_TEST(test_a_change_of_colours_keeps_the_name_a_board_was_shown_with);
  RUN_TEST(test_umlauts_sharp_s_and_accents_show);
  return UNITY_END();
}
