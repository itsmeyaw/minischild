#include <unity.h>

#include <string>

#include "settings/settings_codec.h"

static std::string oversizedDocument() {
  std::string routeDirections;
  for (int i = 1; i <= 200; i++) {
    routeDirections += "\"ddb:920S" + std::to_string(i) + ": :H:j26\", ";
  }
  return R"({"stationId": "de:09162:2", "routeDirectionIds": [)" + routeDirections +
         R"("ddb:920S201: :H:j26"], "platforms": [], "wifiSsid": "home"})";
}

static Settings decodeOrFail(const std::string& json) {
  SettingsResult result = decodeSettings(json);
  TEST_ASSERT_TRUE_MESSAGE(std::holds_alternative<Settings>(result), json.c_str());
  return std::get<Settings>(result);
}

static void assertRejected(const std::string& json) {
  SettingsResult result = decodeSettings(json);
  TEST_ASSERT_TRUE_MESSAGE(std::holds_alternative<SettingsError>(result), json.c_str());
}

static std::string withDisplay(const std::string& values) {
  return R"({"stationId": "de:09162:2", "routeDirectionIds": [], "platforms": [], "wifiSsid": "home")" +
         (values.empty() ? "" : ", " + values) + "}";
}

static Settings storedWithName(const std::string& name) {
  Settings settings{{"de:09162:2", {}, {}}, "home", "", {}, ""};
  settings.stationName = name;
  return settings;
}

void setUp() {}
void tearDown() {}

void test_decodes_settings_with_password() {
  Settings settings = decodeOrFail(
      R"({"stationId": "de:09162:2", "routeDirectionIds": ["ddb:920S1: :H:j26", "ddb:920S1: :R:j26"], "platforms": ["1", "2"], "wifiSsid": "home", "wifiPassword": "correct horse"})");
  TEST_ASSERT_EQUAL_STRING("de:09162:2", settings.boardSelection.stationId.c_str());
  TEST_ASSERT_EQUAL(2, settings.boardSelection.routeDirectionIds.size());
  TEST_ASSERT_EQUAL_STRING("ddb:920S1: :R:j26",
                           settings.boardSelection.routeDirectionIds[1].c_str());
  TEST_ASSERT_EQUAL(2, settings.boardSelection.platforms.size());
  TEST_ASSERT_EQUAL_STRING("2", settings.boardSelection.platforms[1].c_str());
  TEST_ASSERT_EQUAL_STRING("home", settings.wifiSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("correct horse", settings.wifiPassword.c_str());
}

void test_without_a_password_the_network_is_open() {
  Settings settings = decodeOrFail(
      R"({"stationId": "de:09162:6", "routeDirectionIds": [], "platforms": [], "wifiSsid": "cafe"})");
  TEST_ASSERT_EQUAL_STRING("cafe", settings.wifiSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("", settings.wifiPassword.c_str());
}

// Between the WiFi and the Station of a first start.
void test_wifi_without_a_station_is_kept() {
  const Settings decoded = decodeOrFail(encodeSettings({{}, "home", "correct horse", {}, ""}));
  TEST_ASSERT_EQUAL_STRING("", decoded.boardSelection.stationId.c_str());
  TEST_ASSERT_EQUAL_STRING("home", decoded.wifiSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("correct horse", decoded.wifiPassword.c_str());
}

// A network's name is any 32 bytes, and a password any printable ASCII.
void test_any_network_name_and_password_round_trip() {
  const std::string name = "\xff\xc0\x01\n\t\r\"\\/ caf\xc3\xa9 \x7f\x80 0123456789abc";
  std::string password;
  for (char c = ' '; c < ' ' + 63; c++) password += c;
  for (const std::string& secret : {password, std::string("_`abcdefghijklmnopqrstuvwxyz{|}~")}) {
    const Settings decoded = decodeOrFail(encodeSettings({{}, name, secret, {}, ""}));
    TEST_ASSERT_EQUAL_STRING(name.c_str(), decoded.wifiSsid.c_str());
    TEST_ASSERT_EQUAL_STRING(secret.c_str(), decoded.wifiPassword.c_str());
  }
}

void test_rejects_malformed_json() {
  assertRejected(R"({"stationId": "de:09162:2", "routeDirectionIds": [)");
}

void test_rejects_oversized_document() { assertRejected(oversizedDocument()); }

void test_rejects_missing_network() {
  assertRejected(R"({"stationId": "de:09162:2", "routeDirectionIds": [], "platforms": []})");
}

void test_rejects_wrong_type() {
  assertRejected(
      R"({"stationId": "de:09162:2", "routeDirectionIds": "ddb:920S1: :H:j26", "platforms": [], "wifiSsid": "home"})");
}

void test_rejects_document_that_is_not_an_object() { assertRejected(R"(["de:09162:2"])"); }

void test_encoded_settings_round_trip_with_password() {
  Settings settings = decodeOrFail(
      R"({"stationId": "de:09162:2", "routeDirectionIds": ["ddb:920S1: :H:j26", "ddb:920S1: :R:j26"], "platforms": ["1", "2"], "wifiSsid": "home", "wifiPassword": "correct horse"})");
  Settings decoded = decodeOrFail(encodeSettings(settings));
  TEST_ASSERT_EQUAL_STRING("correct horse", decoded.wifiPassword.c_str());
  TEST_ASSERT_EQUAL_STRING("home", decoded.wifiSsid.c_str());
  TEST_ASSERT_EQUAL(2, decoded.boardSelection.routeDirectionIds.size());
}

// As every document written before brightness and Night Hours could be chosen.
void test_a_document_without_brightness_and_night_hours_gets_the_defaults() {
  const DisplaySettings display = decodeOrFail(withDisplay("")).display;

  TEST_ASSERT_EQUAL(80, display.dayBacklight);
  TEST_ASSERT_EQUAL(20, display.nightBacklight);
  TEST_ASSERT_TRUE(display.nightHours.on);
  TEST_ASSERT_EQUAL(22 * 60, display.nightHours.start);
  TEST_ASSERT_EQUAL(7 * 60, display.nightHours.end);
}

// Older firmware refuses a document over 512 bytes, so the defaults take no room.
void test_the_defaults_are_not_written() {
  TEST_ASSERT_EQUAL_STRING(
      R"({"stationId":"","routeDirectionIds":[],"platforms":[],"wifiSsid":"home","wifiPassword":""})",
      encodeSettings({{}, "home", "", {}, ""}).c_str());
}

void test_brightness_and_night_hours_round_trip() {
  Settings settings{{}, "home", "", {}, ""};
  settings.display = {100, 5, {false, 30, 23 * 60 + 30}};

  const DisplaySettings display = decodeOrFail(encodeSettings(settings)).display;

  TEST_ASSERT_EQUAL(100, display.dayBacklight);
  TEST_ASSERT_EQUAL(5, display.nightBacklight);
  TEST_ASSERT_FALSE(display.nightHours.on);
  TEST_ASSERT_EQUAL(30, display.nightHours.start);
  TEST_ASSERT_EQUAL(23 * 60 + 30, display.nightHours.end);
}

void test_a_level_out_of_range_is_brought_into_it() {
  const DisplaySettings display =
      decodeOrFail(withDisplay(R"("dayLevel": 250, "nightLevel": 0)")).display;

  TEST_ASSERT_EQUAL(100, display.dayBacklight);
  TEST_ASSERT_EQUAL(kMinBacklight, display.nightBacklight);
}

void test_a_value_of_the_wrong_kind_gets_the_default_and_keeps_the_rest() {
  const Settings settings = decodeOrFail(
      withDisplay(R"("dayLevel": "high", "nightLevel": 12, "nightOff": 3, "nightStart": 75)"));

  TEST_ASSERT_EQUAL_STRING("home", settings.wifiSsid.c_str());
  TEST_ASSERT_EQUAL(80, settings.display.dayBacklight);
  TEST_ASSERT_EQUAL(12, settings.display.nightBacklight);
  TEST_ASSERT_TRUE(settings.display.nightHours.on);
  TEST_ASSERT_EQUAL(22 * 60, settings.display.nightHours.start);
}

// A time off the half hour or the day, or a start equal to the end, leaves nothing to show.
void test_times_that_cannot_be_chosen_get_the_default_times() {
  for (const char* times :
       {R"("nightStart": 1440, "nightEnd": 60)", R"("nightStart": -30, "nightEnd": 60)",
        R"("nightStart": 60, "nightEnd": 45)", R"("nightStart": 60, "nightEnd": 60)"}) {
    const NightHours hours = decodeOrFail(withDisplay(times)).display.nightHours;
    TEST_ASSERT_EQUAL_MESSAGE(22 * 60, hours.start, times);
    TEST_ASSERT_EQUAL_MESSAGE(7 * 60, hours.end, times);
  }
}

void test_the_stations_name_round_trips() {
  Settings settings = storedWithName("K\u00f6nigsplatz (Stra\u00dfe)");
  TEST_ASSERT_EQUAL_STRING("K\u00f6nigsplatz (Stra\u00dfe)",
                           decodeOrFail(encodeSettings(settings)).stationName.c_str());
}

// As firmware before the name was saved wrote it, or with something else under that name.
void test_a_document_without_a_stations_name_loads_with_none() {
  TEST_ASSERT_EQUAL_STRING("", decodeOrFail(withDisplay("")).stationName.c_str());
  const Settings other = decodeOrFail(withDisplay(R"("stationName": 7)"));
  TEST_ASSERT_EQUAL_STRING("", other.stationName.c_str());
  TEST_ASSERT_EQUAL_STRING("de:09162:2", other.boardSelection.stationId.c_str());
}

void test_no_name_is_not_written() {
  TEST_ASSERT_EQUAL(std::string::npos, encodeSettings(storedWithName("")).find("stationName"));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_decodes_settings_with_password);
  RUN_TEST(test_without_a_password_the_network_is_open);
  RUN_TEST(test_wifi_without_a_station_is_kept);
  RUN_TEST(test_any_network_name_and_password_round_trip);
  RUN_TEST(test_rejects_malformed_json);
  RUN_TEST(test_rejects_oversized_document);
  RUN_TEST(test_rejects_missing_network);
  RUN_TEST(test_rejects_wrong_type);
  RUN_TEST(test_rejects_document_that_is_not_an_object);
  RUN_TEST(test_encoded_settings_round_trip_with_password);
  RUN_TEST(test_a_document_without_brightness_and_night_hours_gets_the_defaults);
  RUN_TEST(test_the_defaults_are_not_written);
  RUN_TEST(test_brightness_and_night_hours_round_trip);
  RUN_TEST(test_a_level_out_of_range_is_brought_into_it);
  RUN_TEST(test_a_value_of_the_wrong_kind_gets_the_default_and_keeps_the_rest);
  RUN_TEST(test_times_that_cannot_be_chosen_get_the_default_times);
  RUN_TEST(test_the_stations_name_round_trips);
  RUN_TEST(test_a_document_without_a_stations_name_loads_with_none);
  RUN_TEST(test_no_name_is_not_written);
  return UNITY_END();
}
