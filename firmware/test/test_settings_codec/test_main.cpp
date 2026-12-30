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
  const Settings decoded = decodeOrFail(encodeSettings({{}, "home", "correct horse"}));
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
    const Settings decoded = decodeOrFail(encodeSettings({{}, name, secret}));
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
  return UNITY_END();
}
