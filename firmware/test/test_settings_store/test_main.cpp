#include <unity.h>

#include <string>
#include <vector>

#include "settings/settings_store.h"

class FakeBackend : public SettingsBackend {
 public:
  std::optional<std::string> stored;
  std::vector<std::string> writes;
  bool failWrites = false;

  std::optional<std::string> read() override { return stored; }

  bool write(const std::string& document) override {
    if (failWrites) return false;
    writes.push_back(document);
    stored = document;
    return true;
  }
};

static Settings defaultSettings() {
  return Settings{{"de:09162:2", {"ddb:920S1: :H:j26"}, {}}, "home", "default secret"};
}

static Settings storedSettings() {
  return Settings{{"de:09162:6", {"ddb:920S9: :H:j26"}, {"9"}}, "old", "stored secret"};
}

void setUp() {}
void tearDown() {}

void test_loads_defaults_when_nothing_stored() {
  FakeBackend backend;
  Settings settings = SettingsStore(backend, defaultSettings()).load();
  TEST_ASSERT_EQUAL_STRING("de:09162:2", settings.boardSelection.stationId.c_str());
  TEST_ASSERT_EQUAL_STRING("home", settings.wifiSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("default secret", settings.wifiPassword.c_str());
}

void test_loads_stored_settings_over_defaults() {
  FakeBackend backend;
  backend.stored = encodeSettings(storedSettings());
  Settings settings = SettingsStore(backend, defaultSettings()).load();
  TEST_ASSERT_EQUAL_STRING("de:09162:6", settings.boardSelection.stationId.c_str());
  TEST_ASSERT_EQUAL_STRING("old", settings.wifiSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("stored secret", settings.wifiPassword.c_str());
}

void test_loads_defaults_when_stored_document_is_corrupt() {
  FakeBackend backend;
  backend.stored = "not json";
  Settings settings = SettingsStore(backend, defaultSettings()).load();
  TEST_ASSERT_EQUAL_STRING("de:09162:2", settings.boardSelection.stationId.c_str());
  TEST_ASSERT_EQUAL_STRING("default secret", settings.wifiPassword.c_str());
}

void test_save_then_load_round_trips_password() {
  FakeBackend backend;
  SettingsStore store(backend, defaultSettings());
  TEST_ASSERT_TRUE(store.save(storedSettings()));
  TEST_ASSERT_EQUAL(1, backend.writes.size());
  Settings settings = store.load();
  TEST_ASSERT_EQUAL_STRING("de:09162:6", settings.boardSelection.stationId.c_str());
  TEST_ASSERT_EQUAL_STRING("old", settings.wifiSsid.c_str());
  TEST_ASSERT_EQUAL_STRING("stored secret", settings.wifiPassword.c_str());
}

void test_failed_save_reports_false() {
  FakeBackend backend;
  backend.failWrites = true;
  TEST_ASSERT_FALSE(SettingsStore(backend, defaultSettings()).save(storedSettings()));
  TEST_ASSERT_FALSE(backend.stored.has_value());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_loads_defaults_when_nothing_stored);
  RUN_TEST(test_loads_stored_settings_over_defaults);
  RUN_TEST(test_loads_defaults_when_stored_document_is_corrupt);
  RUN_TEST(test_save_then_load_round_trips_password);
  RUN_TEST(test_failed_save_reports_false);
  return UNITY_END();
}
