#include <unity.h>

#include <cstdlib>
#include <ctime>

#include "board/night_hours.h"

// A time of day in Munich. The month counts from 1.
static time_t munich(int month, int day, int hour, int minute, int second = 0) {
  std::tm local{};
  local.tm_year = 2027 - 1900;
  local.tm_mon = month - 1;
  local.tm_mday = day;
  local.tm_hour = hour;
  local.tm_min = minute;
  local.tm_sec = second;
  local.tm_isdst = -1;
  return std::mktime(&local);
}

static void assertNight(bool night) { TEST_ASSERT_TRUE(night); }
static void assertDay(bool night) { TEST_ASSERT_FALSE(night); }

void setUp() {}
void tearDown() {}

void test_night_hours_across_midnight_start_and_end_on_the_minute() {
  const NightHours hours;

  assertDay(isNight(hours, munich(1, 10, 21, 59, 59)));
  assertNight(isNight(hours, munich(1, 10, 22, 0)));
  assertNight(isNight(hours, munich(1, 11, 0, 0)));
  assertNight(isNight(hours, munich(1, 11, 6, 59, 59)));
  assertDay(isNight(hours, munich(1, 11, 7, 0)));
}

void test_night_hours_within_one_day() {
  const NightHours hours{true, 60, 5 * 60 + 30};

  assertDay(isNight(hours, munich(1, 10, 0, 59)));
  assertNight(isNight(hours, munich(1, 10, 1, 0)));
  assertNight(isNight(hours, munich(1, 10, 5, 29)));
  assertDay(isNight(hours, munich(1, 10, 5, 30)));
  assertDay(isNight(hours, munich(1, 10, 23, 0)));
}

void test_turned_off_it_is_never_night() {
  assertDay(isNight({false, 22 * 60, 7 * 60}, munich(1, 10, 23, 0)));
}

void test_it_is_not_night_while_the_time_is_unknown() {
  // 23:00 on the first day the ESP32 counts from, which in Munich is within the Night Hours.
  assertDay(isNight({}, 22 * 3600));
}

// The clocks go from 02:00 to 03:00 on 28 March and from 03:00 to 02:00 on 31 October 2027.
void test_the_times_are_those_on_the_wall_when_the_clocks_change() {
  const NightHours hours;
  assertNight(isNight(hours, munich(3, 28, 6, 59)));
  assertDay(isNight(hours, munich(3, 28, 7, 0)));
  assertNight(isNight(hours, munich(10, 31, 6, 59)));
  assertDay(isNight(hours, munich(10, 31, 7, 0)));

  // A start in the hour that is skipped takes effect when the clocks jump past it.
  const NightHours late{true, 2 * 60 + 30, 7 * 60};
  assertDay(isNight(late, munich(3, 28, 1, 59)));
  assertNight(isNight(late, munich(3, 28, 1, 59) + 60));
}

int main() {
  setenv("TZ", kMunichTimeZone, 1);
  tzset();
  UNITY_BEGIN();
  RUN_TEST(test_night_hours_across_midnight_start_and_end_on_the_minute);
  RUN_TEST(test_night_hours_within_one_day);
  RUN_TEST(test_turned_off_it_is_never_night);
  RUN_TEST(test_it_is_not_night_while_the_time_is_unknown);
  RUN_TEST(test_the_times_are_those_on_the_wall_when_the_clocks_change);
  return UNITY_END();
}
