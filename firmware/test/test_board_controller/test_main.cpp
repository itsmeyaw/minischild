#include <unity.h>

#include <list>
#include <optional>
#include <string>
#include <vector>

#include "../immediate_runner.h"
#include "board/board_controller.h"

// 2026-10-19 12:00:00 UTC
static const time_t NOON = 1792411200;

class FakeProvider : public DepartureProvider {
 public:
  FetchResult result = DepartureBoard{};
  int fetches = 0;
  BoardSelection selection;

  FetchResult fetch() override {
    fetches++;
    return result;
  }

  void select(const BoardSelection& chosen) override { selection = chosen; }
};

class FakeView : public BoardView {
 public:
  size_t rowCount = 5;
  int renders = 0;
  int noConnections = 0;
  // Details of the most recent render call.
  bool lastWasNoConnection = false;
  std::vector<std::string> lastRoutes;
  std::optional<time_t> lastStaleSince;
  bool lastHiddenByPlatforms = false;
  time_t lastNow = 0;

  size_t rows() const override { return rowCount; }

  void render(const DepartureBoard& board, time_t now, std::optional<time_t> staleSince) override {
    renders++;
    lastWasNoConnection = false;
    lastRoutes.clear();
    for (const Departure& d : board.departures) lastRoutes.push_back(d.routeShortName);
    lastStaleSince = staleSince;
    lastHiddenByPlatforms = board.hiddenByPlatforms;
    lastNow = now;
  }

  int loadings = 0;

  void renderLoading(time_t now) override {
    loadings++;
    lastWasNoConnection = false;
    lastRoutes.clear();
    lastStaleSince = std::nullopt;
    lastNow = now;
  }

  void renderNoConnection(time_t now) override {
    noConnections++;
    lastWasNoConnection = true;
    lastRoutes.clear();
    lastStaleSince = std::nullopt;
    lastNow = now;
  }
};

class FakeClock : public Clock {
 public:
  time_t current = NOON;

  time_t now() override { return current; }
};

// A runner whose jobs finish only when the test says so.
class HeldRunner : public JobRunner {
 public:
  std::list<Job> jobs;

  void run(Job job) override { jobs.push_back(std::move(job)); }
  void poll() override {}

  // Runs the oldest waiting job and applies its result.
  void finish() {
    TEST_ASSERT_FALSE_MESSAGE(jobs.empty(), "no job waiting");
    const Job job = std::move(jobs.front());
    jobs.pop_front();
    job()();
  }
};

static Departure scheduledAt(const char* route, time_t t) {
  return Departure{route, "Freising", "1", t, ScheduleRelationship::Scheduled, std::nullopt};
}

static DepartureBoard boardWith(std::vector<Departure> departures) {
  return DepartureBoard{"Hauptbahnhof", NOON, std::move(departures)};
}

static FakeProvider provider;
static FakeView view;
static FakeClock clock_;
static ImmediateRunner immediately;
static HeldRunner held;

void setUp() {
  held = HeldRunner{};
  provider = FakeProvider{};
  view = FakeView{};
  clock_ = FakeClock{};
}

void tearDown() {}

void test_first_tick_fetches_and_renders_fresh_board() {
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});

  controller.tick();

  TEST_ASSERT_EQUAL(1, provider.fetches);
  TEST_ASSERT_EQUAL(1, view.renders);
  TEST_ASSERT_FALSE(view.lastStaleSince.has_value());
}

void test_tick_within_the_same_minute_neither_fetches_nor_renders() {
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 30;
  controller.tick();

  TEST_ASSERT_EQUAL(1, provider.fetches);
  TEST_ASSERT_EQUAL(1, view.renders);
}

void test_tick_in_the_next_minute_fetches_and_renders() {
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 60;
  controller.tick();

  TEST_ASSERT_EQUAL(2, provider.fetches);
  TEST_ASSERT_EQUAL(2, view.renders);
}

void test_refresh_lands_on_the_next_full_minute_not_sixty_seconds_later() {
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  clock_.current = NOON + 45;
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 59;
  controller.tick();
  TEST_ASSERT_EQUAL(1, provider.fetches);

  clock_.current = NOON + 60;
  controller.tick();
  TEST_ASSERT_EQUAL(2, provider.fetches);
}

void test_has_no_board_until_a_fetch_succeeds() {
  provider.result = FetchError{"boom"};
  BoardController controller(provider, view, clock_, immediately, {});
  TEST_ASSERT_FALSE(controller.hasBoard());

  controller.tick();
  TEST_ASSERT_FALSE(controller.hasBoard());

  clock_.current = NOON + 60;
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  controller.tick();
  TEST_ASSERT_TRUE(controller.hasBoard());
}

void test_has_a_board_while_old_departures_remain_and_none_once_they_have_left() {
  provider.result = boardWith({scheduledAt("S1", NOON + 30 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();
  provider.result = FetchError{"boom"};

  clock_.current = NOON + 20 * 60;
  controller.tick();
  TEST_ASSERT_TRUE(controller.hasBoard());

  clock_.current = NOON + 31 * 60;
  controller.tick();
  TEST_ASSERT_FALSE(controller.hasBoard());
}

void test_failed_fetch_within_three_minutes_renders_last_good_board_unmarked() {
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 60;
  provider.result = FetchError{"boom"};
  std::optional<FetchError> error = controller.tick();

  TEST_ASSERT_TRUE(error.has_value());
  TEST_ASSERT_EQUAL_STRING("boom", error->message.c_str());
  TEST_ASSERT_EQUAL(2, view.renders);
  TEST_ASSERT_EQUAL(0, view.noConnections);
  TEST_ASSERT_EQUAL(1, view.lastRoutes.size());
  TEST_ASSERT_FALSE(view.lastStaleSince.has_value());
}

void test_failed_fetch_exactly_three_minutes_after_last_good_is_still_unmarked() {
  provider.result = boardWith({scheduledAt("S1", NOON + 30 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 3 * 60;
  provider.result = FetchError{"boom"};
  controller.tick();

  TEST_ASSERT_EQUAL(2, view.renders);
  TEST_ASSERT_FALSE(view.lastStaleSince.has_value());
}

void test_failed_fetch_after_three_minutes_marks_board_stale_since_last_good_fetch() {
  provider.result = boardWith({scheduledAt("S1", NOON + 30 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 3 * 60 + 1;
  provider.result = FetchError{"boom"};
  controller.tick();

  TEST_ASSERT_EQUAL(2, view.renders);
  TEST_ASSERT_EQUAL(0, view.noConnections);
  TEST_ASSERT_TRUE(view.lastStaleSince.has_value());
  TEST_ASSERT_EQUAL(NOON, *view.lastStaleSince);
}

void test_last_good_board_stays_after_ten_minutes_while_departures_remain() {
  provider.result = boardWith({scheduledAt("S1", NOON + 30 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 10 * 60 + 1;
  provider.result = FetchError{"boom"};
  controller.tick();

  TEST_ASSERT_EQUAL(0, view.noConnections);
  TEST_ASSERT_EQUAL(1, view.lastRoutes.size());
  TEST_ASSERT_EQUAL(NOON, *view.lastStaleSince);
}

void test_last_good_board_shows_no_connection_once_its_last_departure_has_left() {
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 6 * 60;
  provider.result = FetchError{"boom"};
  controller.tick();

  TEST_ASSERT_EQUAL(1, view.noConnections);
  TEST_ASSERT_TRUE(view.lastWasNoConnection);
}

void test_departure_in_the_current_minute_keeps_last_good_board_on_screen() {
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 5 * 60 + 59;
  provider.result = FetchError{"boom"};
  controller.tick();

  TEST_ASSERT_EQUAL(0, view.noConnections);
  TEST_ASSERT_EQUAL(1, view.lastRoutes.size());
}

void test_successful_fetch_without_departures_renders_empty_board_not_no_connection() {
  provider.result = boardWith({});
  BoardController controller(provider, view, clock_, immediately, {});

  controller.tick();

  TEST_ASSERT_EQUAL(1, view.renders);
  TEST_ASSERT_EQUAL(0, view.noConnections);
  TEST_ASSERT_EQUAL(0, view.lastRoutes.size());
}

void test_failed_fetch_within_three_minutes_of_an_empty_board_keeps_it_unmarked() {
  provider.result = boardWith({});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 3 * 60;
  provider.result = FetchError{"boom"};
  controller.tick();

  TEST_ASSERT_EQUAL(0, view.noConnections);
  TEST_ASSERT_EQUAL(2, view.renders);
  TEST_ASSERT_EQUAL(0, view.lastRoutes.size());
  TEST_ASSERT_FALSE(view.lastStaleSince.has_value());
}

void test_failed_fetch_three_minutes_after_an_empty_board_shows_no_connection() {
  provider.result = boardWith({});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 3 * 60 + 1;
  provider.result = FetchError{"boom"};
  controller.tick();

  TEST_ASSERT_EQUAL(1, view.noConnections);
  TEST_ASSERT_TRUE(view.lastWasNoConnection);
}

void test_failed_fetch_when_only_other_platforms_remain_keeps_the_empty_board_at_first() {
  Departure other = scheduledAt("B", NOON + 5 * 60);
  other.platformCode = "2";
  provider.result = boardWith({other});
  BoardController controller(provider, view, clock_, immediately, {"1"});
  controller.tick();

  clock_.current = NOON + 60;
  provider.result = FetchError{"boom"};
  controller.tick();

  TEST_ASSERT_EQUAL(0, view.noConnections);
  TEST_ASSERT_EQUAL(2, view.renders);
}

void test_failed_fetch_without_good_board_after_failures_keeps_showing_no_connection() {
  provider.result = FetchError{"boom"};
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 60;
  controller.tick();

  TEST_ASSERT_EQUAL(2, view.noConnections);
}

void test_failure_without_good_board_shows_no_connection() {
  provider.result = FetchError{"boom"};
  BoardController controller(provider, view, clock_, immediately, {});

  std::optional<FetchError> error = controller.tick();

  TEST_ASSERT_TRUE(error.has_value());
  TEST_ASSERT_EQUAL(1, view.noConnections);
  TEST_ASSERT_TRUE(view.lastWasNoConnection);
}

void test_recovery_after_failure_renders_fresh_board() {
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 60;
  provider.result = FetchError{"boom"};
  controller.tick();

  clock_.current = NOON + 120;
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  std::optional<FetchError> error = controller.tick();

  TEST_ASSERT_FALSE(error.has_value());
  TEST_ASSERT_EQUAL(3, view.renders);
  TEST_ASSERT_FALSE(view.lastStaleSince.has_value());
}

void test_board_with_no_departures_after_selection_renders_empty() {
  provider.result = boardWith({scheduledAt("P", NOON - 2 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});

  controller.tick();

  TEST_ASSERT_EQUAL(1, view.renders);
  TEST_ASSERT_EQUAL(0, view.lastRoutes.size());
}

void test_stale_render_reselects_departures_against_current_time() {
  provider.result = boardWith({scheduledAt("A", NOON + 2 * 60), scheduledAt("B", NOON + 8 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 5 * 60;
  provider.result = FetchError{"boom"};
  controller.tick();

  TEST_ASSERT_EQUAL(2, view.renders);
  TEST_ASSERT_EQUAL(1, view.lastRoutes.size());
  TEST_ASSERT_EQUAL_STRING("B", view.lastRoutes[0].c_str());
}

void test_clock_jumping_backwards_fetches_again() {
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON - 30;
  controller.tick();

  TEST_ASSERT_EQUAL(2, provider.fetches);
  TEST_ASSERT_EQUAL(2, view.renders);
}

void test_failure_after_clock_jumped_before_last_good_fetch_renders_no_connection() {
  provider.result = boardWith({scheduledAt("S1", NOON - 60 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  provider.result = FetchError{"boom"};
  clock_.current = NOON - 60 * 60;
  controller.tick();

  TEST_ASSERT_TRUE(view.lastWasNoConnection);
}

void test_board_too_stale_to_show_is_never_shown_again() {
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  clock_.current = NOON + 10 * 60 + 1;
  provider.result = FetchError{"boom"};
  controller.tick();

  clock_.current = NOON + 5 * 60;
  controller.tick();

  TEST_ASSERT_EQUAL(1, view.renders);
  TEST_ASSERT_EQUAL(2, view.noConnections);
  TEST_ASSERT_TRUE(view.lastWasNoConnection);
}

void test_view_receives_only_as_many_departures_as_it_has_rows() {
  view.rowCount = 2;
  provider.result = boardWith({scheduledAt("A", NOON + 5 * 60), scheduledAt("B", NOON + 2 * 60),
                               scheduledAt("C", NOON + 8 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});

  controller.tick();

  TEST_ASSERT_EQUAL(2, view.lastRoutes.size());
  TEST_ASSERT_EQUAL_STRING("B", view.lastRoutes[0].c_str());
  TEST_ASSERT_EQUAL_STRING("A", view.lastRoutes[1].c_str());
}

void test_fresh_render_shows_only_departures_on_listed_platforms() {
  Departure other = scheduledAt("B", NOON + 2 * 60);
  other.platformCode = "2";
  provider.result = boardWith({scheduledAt("A", NOON + 5 * 60), other});
  BoardController controller(provider, view, clock_, immediately, {"1"});

  controller.tick();

  TEST_ASSERT_EQUAL(1, view.lastRoutes.size());
  TEST_ASSERT_EQUAL_STRING("A", view.lastRoutes[0].c_str());
}

void test_stale_render_shows_only_departures_on_listed_platforms() {
  Departure other = scheduledAt("B", NOON + 2 * 60);
  other.platformCode = "2";
  provider.result = boardWith({scheduledAt("A", NOON + 5 * 60), other});
  BoardController controller(provider, view, clock_, immediately, {"1"});
  controller.tick();

  clock_.current = NOON + 60;
  provider.result = FetchError{"boom"};
  controller.tick();

  TEST_ASSERT_EQUAL(2, view.renders);
  TEST_ASSERT_EQUAL(1, view.lastRoutes.size());
  TEST_ASSERT_EQUAL_STRING("A", view.lastRoutes[0].c_str());
}

void test_an_empty_board_tells_whether_the_platforms_are_why() {
  Departure other = scheduledAt("B", NOON + 2 * 60);
  other.platformCode = "2";
  provider.result = boardWith({other});
  BoardController controller(provider, view, clock_, immediately, {"1"});

  controller.tick();
  TEST_ASSERT_TRUE(view.lastRoutes.empty());
  TEST_ASSERT_TRUE(view.lastHiddenByPlatforms);

  clock_.current = NOON + 60;
  provider.result = boardWith({});
  controller.tick();
  TEST_ASSERT_FALSE(view.lastHiddenByPlatforms);
}

void test_select_within_the_same_minute_fetches_again() {
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  controller.select(BoardSelection{"de:09162:2", {}, {}});
  controller.tick();

  TEST_ASSERT_EQUAL(2, provider.fetches);
  TEST_ASSERT_EQUAL(2, view.renders);
}

void test_select_passes_the_station_and_route_directions_to_the_provider() {
  BoardController controller(provider, view, clock_, immediately, {});

  controller.select(BoardSelection{"de:09162:2", {"ID1", "ID2"}, {}});

  TEST_ASSERT_EQUAL_STRING("de:09162:2", provider.selection.stationId.c_str());
  TEST_ASSERT_EQUAL(2, provider.selection.routeDirectionIds.size());
  TEST_ASSERT_EQUAL_STRING("ID2", provider.selection.routeDirectionIds[1].c_str());
}

void test_select_platforms_filter_the_next_render() {
  Departure other = scheduledAt("B", NOON + 2 * 60);
  other.platformCode = "2";
  provider.result = boardWith({scheduledAt("A", NOON + 5 * 60), other});
  BoardController controller(provider, view, clock_, immediately, {});

  controller.select(BoardSelection{"de:09162:2", {}, {"2"}});
  controller.tick();

  TEST_ASSERT_EQUAL(1, view.lastRoutes.size());
  TEST_ASSERT_EQUAL_STRING("B", view.lastRoutes[0].c_str());
}

void test_failed_fetch_after_select_shows_no_connection_not_the_old_board() {
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, immediately, {});
  controller.tick();

  controller.select(BoardSelection{"de:09162:2", {}, {}});
  provider.result = FetchError{"boom"};
  controller.tick();

  TEST_ASSERT_EQUAL(1, view.noConnections);
  TEST_ASSERT_TRUE(view.lastWasNoConnection);
}

void test_tick_does_not_wait_for_the_first_answer_and_shows_loading() {
  provider.result = boardWith({scheduledAt("S1", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, held, {});

  controller.tick();

  TEST_ASSERT_EQUAL(0, provider.fetches);
  TEST_ASSERT_EQUAL(1, view.loadings);
  TEST_ASSERT_EQUAL(0, view.noConnections);

  held.finish();

  TEST_ASSERT_EQUAL(1, view.renders);
  TEST_ASSERT_EQUAL(1, view.lastRoutes.size());
}

void test_new_minute_shows_what_is_known_at_once_and_again_when_the_answer_arrives() {
  provider.result = boardWith({scheduledAt("A", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, held, {});
  controller.tick();
  held.finish();

  clock_.current = NOON + 60;
  provider.result = boardWith({scheduledAt("B", NOON + 5 * 60)});
  controller.tick();

  TEST_ASSERT_EQUAL(2, view.renders);
  TEST_ASSERT_EQUAL(NOON + 60, view.lastNow);
  TEST_ASSERT_EQUAL_STRING("A", view.lastRoutes[0].c_str());
  TEST_ASSERT_FALSE(view.lastStaleSince.has_value());

  held.finish();

  TEST_ASSERT_EQUAL(3, view.renders);
  TEST_ASSERT_EQUAL_STRING("B", view.lastRoutes[0].c_str());
}

void test_minutes_keep_coming_while_one_fetch_runs() {
  provider.result = boardWith({scheduledAt("A", NOON + 30 * 60)});
  BoardController controller(provider, view, clock_, held, {});
  controller.tick();
  held.finish();

  for (int minute = 1; minute <= 4; minute++) {
    clock_.current = NOON + minute * 60;
    controller.tick();
  }

  TEST_ASSERT_EQUAL(1, held.jobs.size());
  TEST_ASSERT_EQUAL(5, view.renders);
  TEST_ASSERT_EQUAL(NOON + 4 * 60, view.lastNow);
}

void test_board_is_marked_old_after_three_minutes_even_if_the_fetch_never_answers() {
  provider.result = boardWith({scheduledAt("A", NOON + 30 * 60)});
  BoardController controller(provider, view, clock_, held, {});
  controller.tick();
  held.finish();

  clock_.current = NOON + 3 * 60;
  controller.tick();
  TEST_ASSERT_FALSE(view.lastStaleSince.has_value());

  clock_.current = NOON + 4 * 60;
  controller.tick();
  TEST_ASSERT_TRUE(view.lastStaleSince.has_value());
  TEST_ASSERT_EQUAL(NOON, *view.lastStaleSince);

  held.finish();
  TEST_ASSERT_FALSE(view.lastStaleSince.has_value());
}

void test_old_board_whose_departures_have_left_shows_loading_until_the_answer() {
  provider.result = boardWith({scheduledAt("A", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, held, {});
  controller.tick();
  held.finish();

  clock_.current = NOON + 60 * 60;  // the Mac slept
  controller.tick();

  TEST_ASSERT_EQUAL(1, view.renders);
  TEST_ASSERT_EQUAL(2, view.loadings);
  TEST_ASSERT_EQUAL(0, view.noConnections);
}

void test_error_of_a_finished_fetch_reaches_the_next_tick_once() {
  provider.result = FetchError{"boom"};
  BoardController controller(provider, view, clock_, held, {});
  TEST_ASSERT_FALSE(controller.tick().has_value());
  held.finish();

  std::optional<FetchError> error = controller.tick();

  TEST_ASSERT_TRUE(error.has_value());
  TEST_ASSERT_EQUAL_STRING("boom", error->message.c_str());
  TEST_ASSERT_FALSE(controller.tick().has_value());
}

void test_no_connection_stays_while_the_next_fetch_runs() {
  provider.result = FetchError{"boom"};
  BoardController controller(provider, view, clock_, held, {});
  controller.tick();
  held.finish();

  clock_.current = NOON + 60;
  controller.tick();

  TEST_ASSERT_EQUAL(2, view.noConnections);
  TEST_ASSERT_EQUAL(1, view.loadings);
}

void test_select_during_a_fetch_drops_its_answer_and_fetches_the_new_station_next() {
  provider.result = boardWith({scheduledAt("OLD", NOON + 5 * 60)});
  BoardController controller(provider, view, clock_, held, {});
  controller.tick();

  controller.select(BoardSelection{"de:09162:6", {}, {}});
  TEST_ASSERT_EQUAL_STRING("", provider.selection.stationId.c_str());
  controller.tick();
  TEST_ASSERT_EQUAL(2, view.loadings);

  held.finish();  // the old Station's fetch
  TEST_ASSERT_EQUAL(0, view.renders);
  held.finish();  // the selection, on the runner like the fetches that use the provider
  TEST_ASSERT_EQUAL_STRING("de:09162:6", provider.selection.stationId.c_str());

  provider.result = boardWith({scheduledAt("NEW", NOON + 5 * 60)});
  held.finish();

  TEST_ASSERT_EQUAL(1, view.renders);
  TEST_ASSERT_EQUAL_STRING("NEW", view.lastRoutes[0].c_str());
  TEST_ASSERT_TRUE(held.jobs.empty());
}

void test_dropped_answer_does_not_end_the_wait_for_the_new_station() {
  BoardController controller(provider, view, clock_, held, {});
  controller.tick();
  controller.select(BoardSelection{"de:09162:6", {}, {}});
  controller.tick();
  held.finish();  // the old Station's fetch

  clock_.current = NOON + 60;
  controller.tick();

  TEST_ASSERT_EQUAL(2, held.jobs.size());  // the selection and one fetch
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_first_tick_fetches_and_renders_fresh_board);
  RUN_TEST(test_tick_within_the_same_minute_neither_fetches_nor_renders);
  RUN_TEST(test_tick_in_the_next_minute_fetches_and_renders);
  RUN_TEST(test_refresh_lands_on_the_next_full_minute_not_sixty_seconds_later);
  RUN_TEST(test_has_no_board_until_a_fetch_succeeds);
  RUN_TEST(test_has_a_board_while_old_departures_remain_and_none_once_they_have_left);
  RUN_TEST(test_failed_fetch_within_three_minutes_renders_last_good_board_unmarked);
  RUN_TEST(test_failed_fetch_exactly_three_minutes_after_last_good_is_still_unmarked);
  RUN_TEST(test_failed_fetch_after_three_minutes_marks_board_stale_since_last_good_fetch);
  RUN_TEST(test_last_good_board_stays_after_ten_minutes_while_departures_remain);
  RUN_TEST(test_last_good_board_shows_no_connection_once_its_last_departure_has_left);
  RUN_TEST(test_departure_in_the_current_minute_keeps_last_good_board_on_screen);
  RUN_TEST(test_successful_fetch_without_departures_renders_empty_board_not_no_connection);
  RUN_TEST(test_failed_fetch_within_three_minutes_of_an_empty_board_keeps_it_unmarked);
  RUN_TEST(test_failed_fetch_three_minutes_after_an_empty_board_shows_no_connection);
  RUN_TEST(test_failed_fetch_when_only_other_platforms_remain_keeps_the_empty_board_at_first);
  RUN_TEST(test_failed_fetch_without_good_board_after_failures_keeps_showing_no_connection);
  RUN_TEST(test_failure_without_good_board_shows_no_connection);
  RUN_TEST(test_recovery_after_failure_renders_fresh_board);
  RUN_TEST(test_board_with_no_departures_after_selection_renders_empty);
  RUN_TEST(test_stale_render_reselects_departures_against_current_time);
  RUN_TEST(test_clock_jumping_backwards_fetches_again);
  RUN_TEST(test_failure_after_clock_jumped_before_last_good_fetch_renders_no_connection);
  RUN_TEST(test_board_too_stale_to_show_is_never_shown_again);
  RUN_TEST(test_view_receives_only_as_many_departures_as_it_has_rows);
  RUN_TEST(test_fresh_render_shows_only_departures_on_listed_platforms);
  RUN_TEST(test_stale_render_shows_only_departures_on_listed_platforms);
  RUN_TEST(test_an_empty_board_tells_whether_the_platforms_are_why);
  RUN_TEST(test_select_within_the_same_minute_fetches_again);
  RUN_TEST(test_select_passes_the_station_and_route_directions_to_the_provider);
  RUN_TEST(test_select_platforms_filter_the_next_render);
  RUN_TEST(test_failed_fetch_after_select_shows_no_connection_not_the_old_board);
  RUN_TEST(test_tick_does_not_wait_for_the_first_answer_and_shows_loading);
  RUN_TEST(test_new_minute_shows_what_is_known_at_once_and_again_when_the_answer_arrives);
  RUN_TEST(test_minutes_keep_coming_while_one_fetch_runs);
  RUN_TEST(test_board_is_marked_old_after_three_minutes_even_if_the_fetch_never_answers);
  RUN_TEST(test_old_board_whose_departures_have_left_shows_loading_until_the_answer);
  RUN_TEST(test_error_of_a_finished_fetch_reaches_the_next_tick_once);
  RUN_TEST(test_no_connection_stays_while_the_next_fetch_runs);
  RUN_TEST(test_select_during_a_fetch_drops_its_answer_and_fetches_the_new_station_next);
  RUN_TEST(test_dropped_answer_does_not_end_the_wait_for_the_new_station);
  return UNITY_END();
}
