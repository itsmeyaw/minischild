#include <unity.h>

#include <cstring>
#include <string>
#include <vector>

#include "fixture.h"
#include "provider/mvv/available_lines_parser.h"
#include "provider/mvv/departures_url.h"
#include "provider/mvv/setup_lookups.h"

class FakeHttp : public HttpGet {
 public:
  HttpResult answer;
  std::string url;

  HttpResult get(const std::string& asked) override {
    url = asked;
    return answer;
  }
};

void setUp() {}
void tearDown() {}

static std::vector<RouteDirection> listFrom(const RouteDirectionListResult& result) {
  const auto* list = std::get_if<std::vector<RouteDirection>>(&result);
  if (!list) {
    TEST_FAIL_MESSAGE("expected Route Directions");
    return {};
  }
  return *list;
}

static std::vector<std::string> idsFrom(const RouteDirectionListResult& result) {
  std::vector<std::string> ids;
  for (const RouteDirection& direction : listFrom(result)) ids.push_back(direction.id);
  return ids;
}

static std::string row(const RouteDirection& direction) {
  return direction.route + "|" + direction.headsign + "|" + direction.id;
}

// The ID's last part changes with the timetable, so it is left off.
void test_parses_all_route_direction_ids_in_order() {
  std::vector<std::string> ids = idsFrom(parseMvvAvailableLines(kMvvAvailableLinesFixture));
  TEST_ASSERT_EQUAL(8, ids.size());
  TEST_ASSERT_EQUAL_STRING("ddb:920S1: :H", ids[0].c_str());
  TEST_ASSERT_EQUAL_STRING("swm:010U5:G:H", ids[1].c_str());
  TEST_ASSERT_EQUAL_STRING("swm:02021:G:H", ids[2].c_str());
  TEST_ASSERT_EQUAL_STRING("swm:32919:G:H", ids[3].c_str());
  TEST_ASSERT_EQUAL_STRING("swm:03054:G:H", ids[4].c_str());
  TEST_ASSERT_EQUAL_STRING("swm:03100:G:R", ids[5].c_str());
  TEST_ASSERT_EQUAL_STRING("swm:33N43:G:H", ids[6].c_str());
  TEST_ASSERT_EQUAL_STRING("swm:20X30:G:H", ids[7].c_str());
}

void test_lists_route_and_headsign_in_mvvs_order() {
  const std::vector<RouteDirection> list = listFrom(parseMvvAvailableLines(kMvvOstbahnhofFixture));

  TEST_ASSERT_EQUAL(38, list.size());
  TEST_ASSERT_EQUAL_STRING("S1|Leuchtenbergring|ddb:920S1: :H", row(list[0]).c_str());
  TEST_ASSERT_EQUAL_STRING("X200|Taufkirchen, Lilienthalstra\u00dfe|mvv:20200: :H",
                           row(list[37]).c_str());
}

void test_long_route_names_are_those_riders_know() {
  const std::vector<RouteDirection> list = listFrom(parseMvvAvailableLines(
      R"({"error":"","lines":[{"number":"Lufthansa Express Bus","direction":"Flughafen","stateless":"mvv:1:G:H:1"}]})"));

  TEST_ASSERT_EQUAL_STRING("LH-Bus|Flughafen|mvv:1:G:H", row(list.at(0)).c_str());
}

void test_looks_up_the_route_directions_of_a_station() {
  FakeHttp http;
  http.answer = std::string(kMvvAvailableLinesFixture);

  const RouteDirectionListResult result = MvvSetupLookups(http).routeDirections("de:09162:5");

  TEST_ASSERT_EQUAL_STRING(mvvAvailableLinesUrl("de:09162:5").c_str(), http.url.c_str());
  TEST_ASSERT_EQUAL(8, listFrom(result).size());
  http.answer = FetchError{"offline"};
  TEST_ASSERT_TRUE(
      std::holds_alternative<FetchError>(MvvSetupLookups(http).routeDirections("de:09162:5")));
}

void test_unknown_station_gives_no_route_directions() {
  std::vector<std::string> ids =
      idsFrom(parseMvvAvailableLines(R"({"error":"","lines":[],"icons":[]})"));
  TEST_ASSERT_TRUE(ids.empty());
}

void test_error_field_is_a_fetch_error() {
  RouteDirectionListResult result = parseMvvAvailableLines(R"({"error":"Haltestelle unbekannt"})");
  const FetchError* error = std::get_if<FetchError>(&result);
  TEST_ASSERT_NOT_NULL(error);
  TEST_ASSERT_NOT_NULL(strstr(error->message.c_str(), "Haltestelle unbekannt"));
}

// Without the list it is not MVV's answer about this Station, so it is no empty result.
void test_an_answer_without_a_list_is_a_fetch_error() {
  for (const char* answer : {"{}", R"({"error":"","lines":{}})"}) {
    TEST_ASSERT_TRUE_MESSAGE(std::holds_alternative<FetchError>(parseMvvAvailableLines(answer)),
                             answer);
  }
}

// Around a timetable change MVV could list the old and the new one side by side.
void test_ids_that_differ_only_in_the_timetable_part_are_listed_once() {
  const std::vector<RouteDirection> list = listFrom(parseMvvAvailableLines(
      R"({"error":"","lines":[{"number":"S1","direction":"Freising","stateless":"ddb:920S1: :H:j26"},{"number":"S1","direction":"Freising","stateless":"ddb:920S1: :H:j27"},{"number":"S1","direction":"Leuchtenbergring","stateless":"ddb:920S1: :R:j27"}]})"));

  TEST_ASSERT_EQUAL(2, list.size());
  TEST_ASSERT_EQUAL_STRING("S1|Freising|ddb:920S1: :H", row(list.at(0)).c_str());
  TEST_ASSERT_EQUAL_STRING("S1|Leuchtenbergring|ddb:920S1: :R", row(list.at(1)).c_str());
}

void test_malformed_json_is_a_fetch_error() {
  RouteDirectionListResult result = parseMvvAvailableLines(std::string(R"({"error":)"));
  TEST_ASSERT_NOT_NULL(std::get_if<FetchError>(&result));
}

void test_builds_the_departures_url_from_parsed_route_directions() {
  std::vector<std::string> ids = idsFrom(parseMvvAvailableLines(
      R"({"error":"","lines":[{"stateless":"ddb:920S1: :H:j26"},{"stateless":"swm:010U3:G:H:016"}]})"));
  // 2026-10-19 12:00:00 UTC
  TEST_ASSERT_EQUAL_STRING(
      "https://www.mvv-muenchen.de/"
      "?eID=departuresFinder&action=get_departures&stop_id=de%3A09162%3A2"
      "&requested_timestamp=1792411200&lines="
      "JmxpbmU9ZGRiJTNBOTIwUzElM0ElMjAlM0FIJmxpbmU9c3dtJTNBMDEwVTMlM0FHJTNBSA%3D%3D",
      mvvDeparturesUrl("de:09162:2", ids, 1792411200).c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_parses_all_route_direction_ids_in_order);
  RUN_TEST(test_lists_route_and_headsign_in_mvvs_order);
  RUN_TEST(test_long_route_names_are_those_riders_know);
  RUN_TEST(test_looks_up_the_route_directions_of_a_station);
  RUN_TEST(test_unknown_station_gives_no_route_directions);
  RUN_TEST(test_error_field_is_a_fetch_error);
  RUN_TEST(test_an_answer_without_a_list_is_a_fetch_error);
  RUN_TEST(test_ids_that_differ_only_in_the_timetable_part_are_listed_once);
  RUN_TEST(test_malformed_json_is_a_fetch_error);
  RUN_TEST(test_builds_the_departures_url_from_parsed_route_directions);
  return UNITY_END();
}
