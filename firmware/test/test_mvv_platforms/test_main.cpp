#include <unity.h>

#include <list>
#include <string>
#include <variant>
#include <vector>

#include "fixture.h"
#include "provider/mvv/departures_url.h"
#include "provider/mvv/setup_lookups.h"

static const char* const kLines = R"({"error":"","lines":[{"stateless":"swm:010U3:G:R:017"}]})";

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

// The Platforms joined by "|", then "(some without)" if a Departure named none.
static std::string platforms(const std::vector<std::string>& routeDirectionIds = {
                                 "swm:010U3:G:R"}) {
  const PlatformListResult result =
      MvvSetupLookups(http).platforms({"de:09162:300", routeDirectionIds, {}});
  if (const FetchError* error = std::get_if<FetchError>(&result)) return "error " + error->message;
  const auto& found = std::get<StationPlatforms>(result);
  std::string all;
  for (const std::string& name : found.names) all += name + "|";
  return found.someWithout ? all + "(some without)" : all;
}

// A Departures request without its timestamp, which the lookup takes from the clock.
static std::string withoutTime(std::string url) {
  const size_t at = url.find("&requested_timestamp=");
  return at == std::string::npos ? url : url.erase(at, url.find("&lines=") - at);
}

static std::string departures(const std::vector<std::string>& routeDirectionIds) {
  return withoutTime(mvvDeparturesUrl("de:09162:300", routeDirectionIds, 0));
}

void test_lists_each_platform_once_as_mvv_names_it() {
  http.answers = {std::string(kMoosach)};

  TEST_ASSERT_EQUAL_STRING("5|Pos. 3|U-Bahn Gleis 2|Pos. 1|Pos. 7|Pos. 5|Pos. 4|Pos. 6|4|Pos. 8|",
                           platforms().c_str());
  TEST_ASSERT_EQUAL(1, http.urls.size());
  TEST_ASSERT_EQUAL_STRING(departures({"swm:010U3:G:R"}).c_str(),
                           withoutTime(http.urls[0]).c_str());
}

void test_leaves_out_empty_names_and_tells_of_them() {
  http.answers = {std::string(kMarienplatz)};

  TEST_ASSERT_EQUAL_STRING("2|1|U-Bahn Gleis 2|U-Bahn Gleis 1|(some without)", platforms().c_str());
}

void test_without_chosen_route_directions_all_of_the_stations_are_asked_for() {
  http.answers = {std::string(kLines), std::string(kMarienplatz)};

  platforms({});

  TEST_ASSERT_EQUAL(2, http.urls.size());
  TEST_ASSERT_EQUAL_STRING(mvvAvailableLinesUrl("de:09162:300").c_str(), http.urls[0].c_str());
  TEST_ASSERT_EQUAL_STRING(departures({"swm:010U3:G:R"}).c_str(),
                           withoutTime(http.urls[1]).c_str());
}

void test_a_station_without_route_directions_has_no_platforms() {
  http.answers = {std::string(R"({"error":"","lines":[]})")};

  TEST_ASSERT_EQUAL_STRING("", platforms({}).c_str());
  TEST_ASSERT_EQUAL(1, http.urls.size());
}

void test_an_answer_of_5_departures_is_asked_for_again() {
  http.answers = {
      std::string(R"({"error":"","departures":[{"track":"1"},{"track":"1"},{"track":"1"},)"
                  R"({"track":"1"},{"track":"1"}]})"),
      std::string(kMarienplatz)};

  TEST_ASSERT_EQUAL_STRING("2|1|U-Bahn Gleis 2|U-Bahn Gleis 1|(some without)", platforms().c_str());
  TEST_ASSERT_EQUAL(2, http.urls.size());
}

void test_spaces_do_not_make_two_platforms_of_one() {
  const auto departure = [](const std::string& track) {
    return R"({"departureDate":"20261230","departurePlanned":"08:00","track":")" + track + "\"}";
  };
  http.answers = {R"({"error":"","departures":[)" + departure("U-Bahn Gleis 1") + "," +
                  departure("U-Bahn  Gleis 1 ") + "," + departure(" ") + "]}"};

  TEST_ASSERT_EQUAL_STRING("U-Bahn Gleis 1|(some without)", platforms().c_str());
}

void test_failed_requests_and_broken_answers_are_errors() {
  http.answers = {FetchError{"HTTP 503"}};
  TEST_ASSERT_EQUAL_STRING("error HTTP 503", platforms().c_str());

  http.answers = {FetchError{"offline"}};
  TEST_ASSERT_EQUAL_STRING("error offline", platforms({}).c_str());

  http.answers = {std::string(R"({"error":"down"})")};
  TEST_ASSERT_EQUAL_STRING("error MVV: down", platforms().c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_lists_each_platform_once_as_mvv_names_it);
  RUN_TEST(test_leaves_out_empty_names_and_tells_of_them);
  RUN_TEST(test_without_chosen_route_directions_all_of_the_stations_are_asked_for);
  RUN_TEST(test_a_station_without_route_directions_has_no_platforms);
  RUN_TEST(test_an_answer_of_5_departures_is_asked_for_again);
  RUN_TEST(test_spaces_do_not_make_two_platforms_of_one);
  RUN_TEST(test_failed_requests_and_broken_answers_are_errors);
  return UNITY_END();
}
