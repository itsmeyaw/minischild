#include <unity.h>

#include "board/backlight.h"

void setUp() {}
void tearDown() {}

void test_a_level_in_range_is_kept() { TEST_ASSERT_EQUAL(42, backlightPercent(42)); }

void test_the_screen_never_goes_below_the_lowest_level() {
  TEST_ASSERT_EQUAL(kMinBacklight, backlightPercent(0));
  TEST_ASSERT_EQUAL(kMinBacklight, backlightPercent(-10));
}

void test_a_level_over_full_is_full() { TEST_ASSERT_EQUAL(100, backlightPercent(250)); }

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_level_in_range_is_kept);
  RUN_TEST(test_the_screen_never_goes_below_the_lowest_level);
  RUN_TEST(test_a_level_over_full_is_full);
  return UNITY_END();
}
