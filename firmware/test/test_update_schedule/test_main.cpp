#include <unity.h>

#include <cstdlib>
#include <ctime>

#include "board/clock.h"
#include "update/update_schedule.h"

// A time in Munich.
static time_t at(int month, int day, int hour, int minute, int second = 0) {
  tm time{};
  time.tm_year = 126;
  time.tm_mon = month - 1;
  time.tm_mday = day;
  time.tm_hour = hour;
  time.tm_min = minute;
  time.tm_sec = second;
  time.tm_isdst = -1;
  return mktime(&time);
}

void setUp() {}

void tearDown() {}

void test_checks_a_minute_after_the_start() {
  UpdateSchedule schedule;

  TEST_ASSERT_FALSE(schedule.due(at(12, 1, 14, 0), 17));
  TEST_ASSERT_FALSE(schedule.due(at(12, 1, 14, 0, 59), 17));
  TEST_ASSERT_TRUE(schedule.due(at(12, 1, 14, 1), 17));
}

// Starts at 14:00 and takes the check after the start.
static UpdateSchedule started(int month, int day, uint32_t random) {
  UpdateSchedule schedule;
  schedule.due(at(month, day, 14, 0), random);
  TEST_ASSERT_TRUE(schedule.due(at(month, day, 14, 1), random));
  return schedule;
}

static void assertDue(UpdateSchedule& schedule, time_t now, uint32_t random) {
  TEST_ASSERT_FALSE_MESSAGE(schedule.due(now - 1, random), "too early");
  TEST_ASSERT_TRUE_MESSAGE(schedule.due(now, random), "not due");
}

void test_then_once_in_the_night_at_the_random_minute() {
  UpdateSchedule schedule = started(12, 1, 77);  // minute 17

  TEST_ASSERT_FALSE(schedule.due(at(12, 1, 23, 59), 0));
  assertDue(schedule, at(12, 2, 3, 17), 42);
  // Not again that night, whatever the answer was.
  TEST_ASSERT_FALSE(schedule.due(at(12, 2, 3, 59), 0));
  // A new minute the next night.
  assertDue(schedule, at(12, 3, 3, 42), 0);
}

void test_a_start_before_the_night_window_keeps_that_night() {
  UpdateSchedule schedule;
  schedule.due(at(12, 2, 1, 0), 30);
  TEST_ASSERT_TRUE(schedule.due(at(12, 2, 1, 1), 30));

  TEST_ASSERT_TRUE(schedule.due(at(12, 2, 3, 30), 30));
}

void test_keeps_to_three_oclock_when_summer_time_starts() {
  UpdateSchedule schedule = started(3, 28, 5);  // the clocks skip 02:00 to 03:00 on the 29th

  assertDue(schedule, at(3, 29, 3, 5), 5);
  assertDue(schedule, at(3, 30, 3, 5), 5);
}

void test_checks_once_when_summer_time_ends() {
  UpdateSchedule schedule = started(10, 24, 5);  // 02:00 to 03:00 happens twice on the 25th

  assertDue(schedule, at(10, 25, 3, 5), 5);
  TEST_ASSERT_FALSE(schedule.due(at(10, 25, 4, 30), 5));
  assertDue(schedule, at(10, 26, 3, 5), 5);
}

int main() {
  setenv("TZ", kMunichTimeZone, 1);
  tzset();
  UNITY_BEGIN();
  RUN_TEST(test_checks_a_minute_after_the_start);
  RUN_TEST(test_then_once_in_the_night_at_the_random_minute);
  RUN_TEST(test_a_start_before_the_night_window_keeps_that_night);
  RUN_TEST(test_keeps_to_three_oclock_when_summer_time_starts);
  RUN_TEST(test_checks_once_when_summer_time_ends);
  return UNITY_END();
}
