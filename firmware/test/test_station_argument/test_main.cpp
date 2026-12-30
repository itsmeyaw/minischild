#include <unity.h>

#include "simulator/station_argument.h"

void setUp() {}
void tearDown() {}

void test_without_an_argument_the_station_is_marienplatz() {
  TEST_ASSERT_EQUAL_STRING("de:09162:2", stationArgument({})->c_str());
}

void test_the_argument_is_the_station_id() {
  TEST_ASSERT_EQUAL_STRING("de:09162:6", stationArgument({"de:09162:6"})->c_str());
}

void test_empty_ids_options_and_further_arguments_are_refused() {
  TEST_ASSERT_FALSE(stationArgument({""}).has_value());
  TEST_ASSERT_FALSE(stationArgument({"--help"}).has_value());
  TEST_ASSERT_FALSE(stationArgument({"de:09162:6", "de:09162:2"}).has_value());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_without_an_argument_the_station_is_marienplatz);
  RUN_TEST(test_the_argument_is_the_station_id);
  RUN_TEST(test_empty_ids_options_and_further_arguments_are_refused);
  return UNITY_END();
}
