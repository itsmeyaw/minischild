#include <unity.h>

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

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_version_on_trial_is_noted_as_being_tried);
  RUN_TEST(test_coming_back_to_another_version_means_the_tried_one_failed);
  RUN_TEST(test_the_tried_version_running_for_good_did_not_fail);
  RUN_TEST(test_a_failed_version_that_is_only_half_saved_ends_up_the_same);
  RUN_TEST(test_an_ordinary_start_changes_nothing);
  return UNITY_END();
}
