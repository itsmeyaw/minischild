#include <unity.h>

#include <string>

#include "settings/settings_codec.h"

static std::string oversizedDocument() {
  std::string routeDirections;
  for (int i = 1; i <= 40; i++) {
    routeDirections += "\"ddb:920S" + std::to_string(i) + ": :H:j26\", ";
  }
  return R"({"stationId": "de:09162:2", "routeDirectionIds": [)" + routeDirections +
         R"("ddb:920S41: :H:j26"], "platforms": [], "wifiSsid": "home"})";
}

static Settings storedSettings() {
  return Settings{{"de:09162:6", {"ddb:920S9: :H:j26"}, {"9"}}, "old", "stored secret"};
}

static Settings decodeOrFail(const std::string& json, const Settings& stored) {
  SettingsResult result = decodeSettings(json, stored);
  TEST_ASSERT_TRUE_MESSAGE(std::holds_alternative<Settings>(result), json.c_str());
  return std::get<Settings>(result);
}

static void assertRejected(const std::string& json) {
  SettingsResult result = decodeSettings(json, storedSettings());
  TEST_ASSERT_TRUE_MESSAGE(std::holds_alternative<SettingsError>(result), json.c_str());
}

void setUp() {}
void tearDown() {}

void test_decodes_settings_with_password() {
  Settings settings = decodeOrFail(
      R"({"stationId": "de:09162:2", "routeDirectionIds": ["ddb:920S1: :H:j26", "ddb:920S1: :R:j26"], "platforms": ["1", "2"], "wifiSsid": "home", "wifiPassword": "correct horse"})",
      storedSettings());
  TEST_ASSERT_EQUAL_STRING("de:09162:2", settings.boardSelection.stationId.c_str());
  TEST_ASSERT_EQUAL(2, settings.boardSelection.routeDirectionIds.size());
  TEST_ASSERT_EQUAL_STRING("ddb:920S1: :R:j26",
                           settings.boardSelection.routeDirectionIds[1].c_str());
  TEST_ASSERT_EQUAL(2, settings.boardSelection.platforms.size());
  TEST_ASSERT_EQUAL_STRING("2", settings.boardSelection.platforms[1].c_str());
  TEST_ASSERT_EQUAL_STRING("home", settings.wifiSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("correct horse", settings.wifiPassword.c_str());
}

void test_missing_password_keeps_stored_password() {
  Settings settings = decodeOrFail(
      R"({"stationId": "de:09162:6", "routeDirectionIds": [], "platforms": [], "wifiSsid": "office"})",
      storedSettings());
  TEST_ASSERT_EQUAL_STRING("de:09162:6", settings.boardSelection.stationId.c_str());
  TEST_ASSERT_EQUAL(0, settings.boardSelection.routeDirectionIds.size());
  TEST_ASSERT_EQUAL(0, settings.boardSelection.platforms.size());
  TEST_ASSERT_EQUAL_STRING("office", settings.wifiSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("stored secret", settings.wifiPassword.c_str());
}

void test_empty_password_keeps_stored_password() {
  Settings settings = decodeOrFail(
      R"({"stationId": "de:09162:6", "routeDirectionIds": [], "platforms": [], "wifiSsid": "office", "wifiPassword": ""})",
      storedSettings());
  TEST_ASSERT_EQUAL_STRING("stored secret", settings.wifiPassword.c_str());
}

void test_rejects_malformed_json() {
  assertRejected(R"({"stationId": "de:09162:2", "routeDirectionIds": [)");
}

void test_rejects_oversized_document() { assertRejected(oversizedDocument()); }

void test_rejects_missing_station() {
  assertRejected(R"({"routeDirectionIds": [], "platforms": [], "wifiSsid": "home"})");
}

void test_rejects_wrong_type() {
  assertRejected(
      R"({"stationId": "de:09162:2", "routeDirectionIds": "ddb:920S1: :H:j26", "platforms": [], "wifiSsid": "home"})");
}

void test_rejects_document_that_is_not_an_object() { assertRejected(R"(["de:09162:2"])"); }

void test_encoded_settings_round_trip_with_password() {
  Settings settings = decodeOrFail(
      R"({"stationId": "de:09162:2", "routeDirectionIds": ["ddb:920S1: :H:j26", "ddb:920S1: :R:j26"], "platforms": ["1", "2"], "wifiSsid": "home", "wifiPassword": "correct horse"})",
      storedSettings());
  Settings decoded = decodeOrFail(encodeSettings(settings), storedSettings());
  TEST_ASSERT_EQUAL_STRING("correct horse", decoded.wifiPassword.c_str());
  TEST_ASSERT_EQUAL_STRING("home", decoded.wifiSsid.c_str());
  TEST_ASSERT_EQUAL(2, decoded.boardSelection.routeDirectionIds.size());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_decodes_settings_with_password);
  RUN_TEST(test_missing_password_keeps_stored_password);
  RUN_TEST(test_empty_password_keeps_stored_password);
  RUN_TEST(test_rejects_malformed_json);
  RUN_TEST(test_rejects_oversized_document);
  RUN_TEST(test_rejects_missing_station);
  RUN_TEST(test_rejects_wrong_type);
  RUN_TEST(test_rejects_document_that_is_not_an_object);
  RUN_TEST(test_encoded_settings_round_trip_with_password);
  return UNITY_END();
}
