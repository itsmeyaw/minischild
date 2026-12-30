#include <unity.h>

#include <string>
#include <vector>

#include "network/wifi_radio.h"

void setUp() {}
void tearDown() {}

static std::string names(const std::vector<WifiNetwork>& networks) {
  std::string all;
  for (const WifiNetwork& network : networks) all += network.name + "|";
  return all;
}

void test_networks_are_listed_strongest_first() {
  const auto listed = listedNetworks({{"far", -80, WifiSecurity::Password},
                                      {"near", -30, WifiSecurity::Open},
                                      {"middle", -55, WifiSecurity::Password}});

  TEST_ASSERT_EQUAL_STRING("near|middle|far|", names(listed).c_str());
}

void test_each_name_is_listed_once_as_its_strongest_entry() {
  const auto listed = listedNetworks({{"mesh", -80, WifiSecurity::Password},
                                      {"other", -60, WifiSecurity::Password},
                                      {"mesh", -40, WifiSecurity::Open}});

  TEST_ASSERT_EQUAL_STRING("mesh|other|", names(listed).c_str());
  TEST_ASSERT_TRUE(listed[0].security == WifiSecurity::Open);
}

void test_hidden_networks_and_those_that_cannot_be_joined_are_left_out() {
  const auto listed = listedNetworks({{"", -30, WifiSecurity::Open},
                                      {"office", -40, WifiSecurity::Unsupported},
                                      {"office", -70, WifiSecurity::Password},
                                      {"home", -50, WifiSecurity::Password}});

  TEST_ASSERT_EQUAL_STRING("home|", names(listed).c_str());
}

static void assertPrintable(const std::string& expected, const std::string& name) {
  TEST_ASSERT_EQUAL_STRING(expected.c_str(), printableName(name).c_str());
}

void test_a_name_in_utf8_is_shown_as_it_is() {
  assertPrintable("Caf\u00e9 \u20ac \U0001F600", "Caf\u00e9 \u20ac \U0001F600");
}

void test_bytes_that_are_no_text_are_shown_as_question_marks() {
  assertPrintable("a?b",
                  "a\xff"
                  "b");
  assertPrintable("??", "\xc0\xaf");        // overlong
  assertPrintable("???", "\xed\xa0\x80");   // half of a surrogate pair
  assertPrintable("cut??", "cut\xe2\x82");  // ends inside a character
  assertPrintable("two?lines?", "two\nlines\x7f");
  assertPrintable("??", "\xc2\x85");
}

static void assertFailure(JoinResult expected, uint8_t reason) {
  TEST_ASSERT_TRUE(joinFailure(reason) == expected);
}

void test_tells_why_a_join_failed() {
  assertFailure(JoinResult::OutOfReach, 201);
  assertFailure(JoinResult::WrongPassword, 202);
  assertFailure(JoinResult::WrongPassword, 15);
  assertFailure(JoinResult::WrongPassword, 204);
  assertFailure(JoinResult::Failed, 2);
  assertFailure(JoinResult::Failed, 36);
}

// Reason 8 is the Device leaving the network it was on.
void test_leaving_a_network_is_no_failure() { TEST_ASSERT_FALSE(joinFailure(8).has_value()); }

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_networks_are_listed_strongest_first);
  RUN_TEST(test_each_name_is_listed_once_as_its_strongest_entry);
  RUN_TEST(test_hidden_networks_and_those_that_cannot_be_joined_are_left_out);
  RUN_TEST(test_a_name_in_utf8_is_shown_as_it_is);
  RUN_TEST(test_bytes_that_are_no_text_are_shown_as_question_marks);
  RUN_TEST(test_tells_why_a_join_failed);
  RUN_TEST(test_leaving_a_network_is_no_failure);
  return UNITY_END();
}
