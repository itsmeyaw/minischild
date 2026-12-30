#include <unity.h>

#include <cstdint>

#include "update/trial.h"

void setUp() {}

void tearDown() {}

void test_a_version_on_trial_is_noted_as_being_tried() {
  const TrialRecord record = atStart({"", "v1.1.0"}, "v1.2.0", true);

  TEST_ASSERT_EQUAL_STRING("v1.2.0", record.trying.c_str());
  TEST_ASSERT_EQUAL_STRING("v1.1.0", record.failed.c_str());
}

void test_coming_back_to_another_version_means_the_tried_one_failed() {
  const TrialRecord record = atStart({"v1.2.0", ""}, "v1.0.0", false);

  TEST_ASSERT_EQUAL_STRING("", record.trying.c_str());
  TEST_ASSERT_EQUAL_STRING("v1.2.0", record.failed.c_str());
}

void test_the_tried_version_running_for_good_did_not_fail() {
  const TrialRecord record = atStart({"v1.2.0", "v1.1.0"}, "v1.2.0", false);

  TEST_ASSERT_EQUAL_STRING("", record.trying.c_str());
  TEST_ASSERT_EQUAL_STRING("v1.1.0", record.failed.c_str());
}

void test_an_undone_version_that_works_the_second_time_is_forgotten() {
  const TrialRecord record = atStart({"v1.2.0", "v1.2.0"}, "v1.2.0", false);

  TEST_ASSERT_EQUAL_STRING("", record.trying.c_str());
  TEST_ASSERT_EQUAL_STRING("", record.failed.c_str());
}

void test_a_failed_version_that_is_only_half_saved_ends_up_the_same() {
  const TrialRecord record = atStart({"v1.2.0", "v1.2.0"}, "v1.0.0", false);

  TEST_ASSERT_EQUAL_STRING("", record.trying.c_str());
  TEST_ASSERT_EQUAL_STRING("v1.2.0", record.failed.c_str());
}

void test_an_ordinary_start_changes_nothing() {
  const TrialRecord record = atStart({"", "v1.1.0"}, "v1.0.0", false);

  TEST_ASSERT_EQUAL_STRING("", record.trying.c_str());
  TEST_ASSERT_EQUAL_STRING("v1.1.0", record.failed.c_str());
}

constexpr uint32_t kMinute = 60 * 1000;

void test_a_version_is_kept_after_2_minutes_on_wifi() {
  TrialClock clock;

  TEST_ASSERT_FALSE(clock.keeps(5000, true));
  TEST_ASSERT_FALSE(clock.keeps(5000 + 2 * kMinute - 1, true));
  TEST_ASSERT_TRUE(clock.keeps(5000 + 2 * kMinute, true));
}

void test_the_2_minutes_count_from_a_late_first_join() {
  TrialClock clock;

  clock.keeps(0, false);
  TEST_ASSERT_FALSE(clock.keeps(7 * kMinute, true));
  TEST_ASSERT_FALSE(clock.keeps(9 * kMinute - 1, true));
  TEST_ASSERT_TRUE(clock.keeps(9 * kMinute, true));
}

void test_without_wifi_at_the_2_minutes_it_waits_for_it() {
  TrialClock clock;

  TEST_ASSERT_FALSE(clock.keeps(0, true));
  clock.keeps(kMinute, false);
  TEST_ASSERT_FALSE(clock.keeps(2 * kMinute, false));
  TEST_ASSERT_TRUE(clock.keeps(3 * kMinute, true));
}

void test_a_version_that_never_joins_is_not_kept() {
  TrialClock clock;

  TEST_ASSERT_FALSE(clock.keeps(0, false));
  TEST_ASSERT_FALSE(clock.keeps(10 * kMinute, false));
}

void test_the_millisecond_counter_may_start_over() {
  TrialClock clock;
  const uint32_t joined = UINT32_MAX - 1000;

  TEST_ASSERT_FALSE(clock.keeps(joined, true));
  TEST_ASSERT_FALSE(clock.keeps(joined + 2 * kMinute - 1, true));
  TEST_ASSERT_TRUE(clock.keeps(joined + 2 * kMinute, true));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_version_on_trial_is_noted_as_being_tried);
  RUN_TEST(test_coming_back_to_another_version_means_the_tried_one_failed);
  RUN_TEST(test_the_tried_version_running_for_good_did_not_fail);
  RUN_TEST(test_an_undone_version_that_works_the_second_time_is_forgotten);
  RUN_TEST(test_a_failed_version_that_is_only_half_saved_ends_up_the_same);
  RUN_TEST(test_an_ordinary_start_changes_nothing);
  RUN_TEST(test_a_version_is_kept_after_2_minutes_on_wifi);
  RUN_TEST(test_the_2_minutes_count_from_a_late_first_join);
  RUN_TEST(test_without_wifi_at_the_2_minutes_it_waits_for_it);
  RUN_TEST(test_a_version_that_never_joins_is_not_kept);
  RUN_TEST(test_the_millisecond_counter_may_start_over);
  return UNITY_END();
}
