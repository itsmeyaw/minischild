#include <unity.h>

#include <list>
#include <string>
#include <variant>
#include <vector>

#include "fixture.h"
#include "provider/mvv/departure_provider.h"
#include "provider/mvv/departures_url.h"

static const char* const kStation = "de:09162:2";
static std::vector<std::string> directions() { return {"ddb:920S1: :H:j26"}; }

static const char* const kOneDeparture =
    R"({"error":"","departures":[{"line":{"number":"U6"},"direction":"Garching",)"
    R"("station":{"name":"Marienplatz"},"departureDate":"20261019",)"
    R"("departurePlanned":"23:33","departureLive":"23:33"}]})";
static const char* const kNoDeparture = R"({"error":"","departures":[]})";
static const char* const kLines = R"({"error":"","lines":[{"stateless":"swm:010U6:G:R:016"}]})";
static const char* const kStopName = R"({"locations":[{"id":"de:09162:2","name":"Marienplatz"}]})";

// Answers requests in the order given and remembers what was asked for.
class FakeHttp : public HttpGet {
 public:
  std::list<HttpResult> answers;
  std::vector<std::string> urls;

  HttpResult get(const std::string& url) override {
    urls.push_back(url);
    if (answers.empty()) return FetchError{"no answer prepared"};
    HttpResult answer = answers.front();
    answers.pop_front();
    return answer;
  }
};

static FakeHttp http;

void setUp() { http = FakeHttp{}; }
void tearDown() {}

static DepartureBoard boardOf(const FetchResult& result) {
  TEST_ASSERT_TRUE_MESSAGE(std::holds_alternative<DepartureBoard>(result), "expected a board");
  return std::get<DepartureBoard>(result);
}

static std::string errorOf(const FetchResult& result) {
  TEST_ASSERT_TRUE_MESSAGE(std::holds_alternative<FetchError>(result), "expected an error");
  return std::get<FetchError>(result).message;
}

static bool asksFor(const std::string& url, const char* part) {
  return url.find(part) != std::string::npos;
}

void test_requests_the_departures_of_the_station_and_route_directions() {
  http.answers = {std::string(kOneDeparture)};
  MvvDepartureProvider provider(http, kStation, directions());

  const DepartureBoard board = boardOf(provider.fetch());

  TEST_ASSERT_EQUAL(1, http.urls.size());
  TEST_ASSERT_EQUAL_STRING(mvvDeparturesUrl(kStation, directions(), board.timestamp).c_str(),
                           http.urls[0].c_str());
  TEST_ASSERT_EQUAL_STRING("Marienplatz", board.stopName.c_str());
  TEST_ASSERT_EQUAL(1, board.departures.size());
  TEST_ASSERT_EQUAL_STRING("Garching", board.departures[0].tripHeadsign.c_str());
}

void test_without_route_directions_looks_up_all_of_the_stations_once() {
  http.answers = {std::string(kLines), std::string(kOneDeparture), std::string(kOneDeparture)};
  MvvDepartureProvider provider(http, kStation, {});

  boardOf(provider.fetch());
  boardOf(provider.fetch());

  TEST_ASSERT_EQUAL(3, http.urls.size());
  TEST_ASSERT_EQUAL_STRING(mvvAvailableLinesUrl(kStation).c_str(), http.urls[0].c_str());
  TEST_ASSERT_TRUE(asksFor(http.urls[1], "action=get_departures"));
  TEST_ASSERT_TRUE(asksFor(http.urls[2], "action=get_departures"));
}

void test_failed_route_direction_lookup_is_the_error_and_is_tried_again() {
  http.answers = {FetchError{"HTTP 500"}, std::string(kLines), std::string(kOneDeparture)};
  MvvDepartureProvider provider(http, kStation, {});

  TEST_ASSERT_EQUAL_STRING("HTTP 500", errorOf(provider.fetch()).c_str());
  TEST_ASSERT_EQUAL(1, http.urls.size());
  boardOf(provider.fetch());
}

void test_without_departures_looks_up_the_station_name_once() {
  http.answers = {std::string(kNoDeparture), std::string(kStopName), std::string(kNoDeparture)};
  MvvDepartureProvider provider(http, kStation, directions());

  TEST_ASSERT_EQUAL_STRING("Marienplatz", boardOf(provider.fetch()).stopName.c_str());
  TEST_ASSERT_EQUAL_STRING("Marienplatz", boardOf(provider.fetch()).stopName.c_str());

  TEST_ASSERT_EQUAL(3, http.urls.size());
  TEST_ASSERT_EQUAL_STRING(mvvStopFinderUrl(kStation).c_str(), http.urls[1].c_str());
}

void test_failed_station_name_lookup_leaves_the_name_empty_and_is_tried_again() {
  http.answers = {std::string(kNoDeparture), FetchError{"HTTP 500"}, std::string(kNoDeparture),
                  std::string(kStopName)};
  MvvDepartureProvider provider(http, kStation, directions());

  TEST_ASSERT_EQUAL_STRING("", boardOf(provider.fetch()).stopName.c_str());
  TEST_ASSERT_EQUAL_STRING("Marienplatz", boardOf(provider.fetch()).stopName.c_str());
}

void test_station_without_route_directions_has_an_empty_board_without_asking_for_departures() {
  http.answers = {std::string(R"({"error":"","lines":[]})"), std::string(kStopName)};
  MvvDepartureProvider provider(http, kStation, {});

  const DepartureBoard board = boardOf(provider.fetch());

  TEST_ASSERT_EQUAL(0, board.departures.size());
  TEST_ASSERT_EQUAL_STRING("Marienplatz", board.stopName.c_str());
  TEST_ASSERT_EQUAL(2, http.urls.size());
}

void test_request_errors_and_bad_answers_are_the_fetch_error() {
  http.answers = {FetchError{"HTTP 503"}, std::string(R"({"error":"down"})"),
                  std::string(R"({"departures":[)")};
  MvvDepartureProvider provider(http, kStation, directions());

  TEST_ASSERT_EQUAL_STRING("HTTP 503", errorOf(provider.fetch()).c_str());
  TEST_ASSERT_EQUAL_STRING("MVV: down", errorOf(provider.fetch()).c_str());
  TEST_ASSERT_EQUAL_STRING("MVV JSON: IncompleteInput", errorOf(provider.fetch()).c_str());
}

void test_select_asks_for_the_new_station_and_forgets_what_it_looked_up() {
  http.answers = {std::string(kLines),
                  std::string(kNoDeparture),
                  std::string(kStopName),
                  std::string(kLines),
                  std::string(kNoDeparture),
                  std::string(R"({"locations":[{"id":"de:09162:6","name":"Hauptbahnhof"}]})")};
  MvvDepartureProvider provider(http, kStation, {});
  provider.fetch();

  provider.select(BoardSelection{"de:09162:6", {}, {}});

  TEST_ASSERT_EQUAL_STRING("Hauptbahnhof", boardOf(provider.fetch()).stopName.c_str());
  TEST_ASSERT_EQUAL(6, http.urls.size());
  TEST_ASSERT_EQUAL_STRING(mvvAvailableLinesUrl("de:09162:6").c_str(), http.urls[3].c_str());
}

void test_the_header_name_leaves_out_munich_wherever_it_comes_from() {
  const char* const departure =
      R"json({"error":"","departures":[{"station":{"name":"M\u00fcnchen, Hauptbahnhof  (U, Tram)"},)json"
      R"json("departureDate":"20261019","departurePlanned":"23:33"}]})json";
  const char* const stopName =
      R"({"locations":[{"id":"de:09162:2","name":"M\u00fcnchen, Marienplatz"}]})";
  http.answers = {std::string(departure), std::string(kNoDeparture), std::string(stopName)};
  MvvDepartureProvider provider(http, kStation, directions());

  TEST_ASSERT_EQUAL_STRING("Hauptbahnhof (U, Tram)", boardOf(provider.fetch()).stopName.c_str());
  TEST_ASSERT_EQUAL_STRING("Marienplatz", boardOf(provider.fetch()).stopName.c_str());
}

// MVV now and then sends just the first 5 Departures of its answer.
static size_t departuresShown(std::list<HttpResult> answers, size_t requests) {
  http.answers = std::move(answers);
  MvvDepartureProvider provider(http, kStation, directions());

  const DepartureBoard board = boardOf(provider.fetch());

  TEST_ASSERT_EQUAL(requests, http.urls.size());
  TEST_ASSERT_EQUAL_STRING(http.urls.front().c_str(), http.urls.back().c_str());
  return board.departures.size();
}

void test_an_answer_of_5_is_asked_for_again_and_the_longer_one_shown() {
  // One of the 5 is sent twice, which leaves 4: MVV's count is what tells.
  TEST_ASSERT_EQUAL(8, departuresShown({std::string(kShortAnswer), std::string(kFullAnswer)}, 2));
}

void test_an_answer_of_5_stays_when_asking_again_fails() {
  for (const HttpResult& again :
       {HttpResult{FetchError{"HTTP 503"}}, HttpResult{std::string(R"({"error":"down"})")},
        HttpResult{std::string(R"({"departures":[)")},
        HttpResult{std::string(R"({"error":"down","departures":[{},{},{},{},{},{}]})")}}) {
    http = FakeHttp{};
    TEST_ASSERT_EQUAL(4, departuresShown({std::string(kShortAnswer), again}, 2));
  }
}

// A Station can have just 5 left: that costs one request more, and no further one.
void test_an_answer_of_5_is_asked_for_only_once_more() {
  TEST_ASSERT_EQUAL(
      4, departuresShown(
             {std::string(kShortAnswer), std::string(kShortAnswer), std::string(kFullAnswer)}, 2));
}

void test_a_shorter_second_answer_does_not_replace_the_first() {
  TEST_ASSERT_EQUAL(4, departuresShown({std::string(kShortAnswer), std::string(kNoDeparture)}, 2));
}

void test_an_answer_of_another_length_is_not_asked_for_again() {
  TEST_ASSERT_EQUAL(8, departuresShown({std::string(kFullAnswer)}, 1));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_requests_the_departures_of_the_station_and_route_directions);
  RUN_TEST(test_without_route_directions_looks_up_all_of_the_stations_once);
  RUN_TEST(test_failed_route_direction_lookup_is_the_error_and_is_tried_again);
  RUN_TEST(test_without_departures_looks_up_the_station_name_once);
  RUN_TEST(test_failed_station_name_lookup_leaves_the_name_empty_and_is_tried_again);
  RUN_TEST(test_station_without_route_directions_has_an_empty_board_without_asking_for_departures);
  RUN_TEST(test_request_errors_and_bad_answers_are_the_fetch_error);
  RUN_TEST(test_select_asks_for_the_new_station_and_forgets_what_it_looked_up);
  RUN_TEST(test_the_header_name_leaves_out_munich_wherever_it_comes_from);
  RUN_TEST(test_an_answer_of_5_is_asked_for_again_and_the_longer_one_shown);
  RUN_TEST(test_an_answer_of_5_stays_when_asking_again_fails);
  RUN_TEST(test_an_answer_of_5_is_asked_for_only_once_more);
  RUN_TEST(test_a_shorter_second_answer_does_not_replace_the_first);
  RUN_TEST(test_an_answer_of_another_length_is_not_asked_for_again);
  return UNITY_END();
}
