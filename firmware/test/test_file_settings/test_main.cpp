#include <unity.h>

#include <cstdio>

#include "settings/settings_store.h"
#include "simulator/file_settings_backend.h"

static const char* const kPath = ".pio/test_file_settings.json";

void setUp() { std::remove(kPath); }
void tearDown() { std::remove(kPath); }

static Settings at(const char* stationId) { return {{stationId, {}, {}}, "simulator", "", {}, ""}; }

void test_nothing_is_stored_before_the_first_save() {
  TEST_ASSERT_FALSE(FileSettingsBackend(kPath).read().has_value());
}

void test_a_saved_station_is_still_there_after_a_restart() {
  FileSettingsBackend before(kPath);
  TEST_ASSERT_TRUE(SettingsStore(before, at("de:09162:2")).save(at("de:09162:1500")));
  TEST_ASSERT_TRUE(SettingsStore(before, at("de:09162:2")).save(at("de:09162:6")));

  FileSettingsBackend after(kPath);
  const Settings loaded = SettingsStore(after, at("de:09162:2")).load();

  TEST_ASSERT_EQUAL_STRING("de:09162:6", loaded.boardSelection.stationId.c_str());
}

void test_a_file_that_cannot_be_written_reports_failure() {
  TEST_ASSERT_FALSE(FileSettingsBackend(".pio/no/such/folder.json").write("{}"));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_nothing_is_stored_before_the_first_save);
  RUN_TEST(test_a_saved_station_is_still_there_after_a_restart);
  RUN_TEST(test_a_file_that_cannot_be_written_reports_failure);
  return UNITY_END();
}
