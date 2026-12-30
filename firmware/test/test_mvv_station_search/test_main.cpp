#include <unity.h>

#include <string>
#include <variant>
#include <vector>

#include "fixture.h"
#include "provider/mvv/setup_lookups.h"
#include "provider/mvv/station_name.h"

class FakeHttp : public HttpGet {
 public:
  HttpResult answer;
  std::string url;

  HttpResult get(const std::string& asked) override {
    url = asked;
    return answer;
  }
};

static FakeHttp http;

void setUp() {
  http.answer = std::string(kNoHit);
  http.url.clear();
}
void tearDown() {}

// "id=name" of every Station found, joined by "|".
static std::string search(const std::string& text) {
  const StationSearchResult result = MvvSetupLookups(http).searchStations(text);
  if (const FetchError* error = std::get_if<FetchError>(&result)) return "error " + error->message;
  std::string found;
  for (const Station& station : std::get<std::vector<Station>>(result)) {
    found += station.id + "=" + station.name + "|";
  }
  return found;
}

void test_asks_for_stations_with_the_text_percent_encoded() {
  search("F\u00fcrst Ried&x");

  TEST_ASSERT_EQUAL_STRING(
      "https://efa.mvv-muenchen.de/ng/XML_STOPFINDER_REQUEST?outputFormat=rapidJSON&type_sf=any"
      "&anyObjFilter_sf=2&anyMaxSizeHitList=20&name_sf=F%C3%BCrst%20Ried%26x",
      http.url.c_str());
}

void test_keeps_only_stations() {
  http.answer = std::string(kFurstenried);

  TEST_ASSERT_EQUAL_STRING(
      "de:09162:1500=F\u00fcrstenried West|de:09162:1602=F\u00fcrstenrieder Stra\u00dfe|",
      search("Furstenried").c_str());
}

void test_leaves_out_munich_but_no_other_town() {
  http.answer = std::string(kMar);

  TEST_ASSERT_EQUAL_STRING(
      "de:09162:2=Marienplatz|de:09175:3970=Markt Schwaben, Markt Schwaben|"
      "de:09162:370=Moosacher St.-Martins-Platz|",
      search("Mar").c_str());
}

void test_leaves_out_a_station_without_a_name_to_show() {
  http.answer =
      std::string(R"({"locations":[{"id":"de:1","isGlobalId":true,"type":"stop"},)"
                  R"({"id":"de:2","isGlobalId":true,"type":"stop","name":"M\u00fcnchen, "},)"
                  R"({"id":"de:3","isGlobalId":true,"type":"stop","name":"Laim"}]})");

  TEST_ASSERT_EQUAL_STRING("de:3=Laim|", search("Lai").c_str());
}

void test_finds_nothing() { TEST_ASSERT_EQUAL_STRING("", search("Qxzvwj").c_str()); }

void test_a_failed_request_and_a_broken_answer_are_errors() {
  http.answer = FetchError{"offline"};
  TEST_ASSERT_EQUAL_STRING("error offline", search("Mar").c_str());

  http.answer = std::string("<html>");
  TEST_ASSERT_EQUAL_STRING("error MVV: no stop list", search("Mar").c_str());

  http.answer = std::string(R"({"locations":)");
  TEST_ASSERT_EQUAL_STRING("error MVV JSON: IncompleteInput", search("Mar").c_str());
}

void test_shown_names_have_single_spaces() {
  TEST_ASSERT_EQUAL_STRING("Hauptbahnhof (U, Tram)",
                           mvvStationName("M\u00fcnchen, Hauptbahnhof  (U, Tram)").c_str());
  TEST_ASSERT_EQUAL_STRING("Marienplatz", mvvStationName("Marienplatz").c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_asks_for_stations_with_the_text_percent_encoded);
  RUN_TEST(test_keeps_only_stations);
  RUN_TEST(test_leaves_out_munich_but_no_other_town);
  RUN_TEST(test_leaves_out_a_station_without_a_name_to_show);
  RUN_TEST(test_finds_nothing);
  RUN_TEST(test_a_failed_request_and_a_broken_answer_are_errors);
  RUN_TEST(test_shown_names_have_single_spaces);
  return UNITY_END();
}
