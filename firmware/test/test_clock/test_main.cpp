#include <unity.h>

#include "board/clock.h"

void setUp() {}
void tearDown() {}

// An ESP32 starts counting from 1970 after power-on.
void test_a_clock_that_counts_from_power_on_is_not_set() {
  TEST_ASSERT_FALSE(clockIsSet(0));
  TEST_ASSERT_FALSE(clockIsSet(60 * 60));
}

// Tue 29 Dec 2026, 14:32:00 in Munich
void test_a_current_time_is_set() { TEST_ASSERT_TRUE(clockIsSet(1798551120)); }

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_clock_that_counts_from_power_on_is_not_set);
  RUN_TEST(test_a_current_time_is_set);
  return UNITY_END();
}
