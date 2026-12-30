#include <unity.h>

#include "update/version.h"

void setUp() {}

void tearDown() {}

void test_only_a_tag_is_a_release_version() {
  TEST_ASSERT_TRUE(releaseVersion("v1.2.3").has_value());
  TEST_ASSERT_TRUE(releaseVersion("v0.10.400").has_value());
  for (const char* other :
       {"", "1.2.3", "v1.2", "v1.2.3.4", "v1.2.3-1-g95b546a", "v1.2.3-dirty", "v1..3", "v1.2.x",
        "v1.2.3 ", "95b546a", "unknown", "v1.2.1234567890"}) {
    TEST_ASSERT_FALSE_MESSAGE(releaseVersion(other).has_value(), other);
  }
}

static void assertOrder(const char* later, const char* earlier) {
  TEST_ASSERT_TRUE_MESSAGE(isNewer(later, earlier), later);
  TEST_ASSERT_FALSE_MESSAGE(isNewer(earlier, later), later);
}

void test_newer_compares_numbers_not_text() {
  assertOrder("v1.10.0", "v1.9.0");
  assertOrder("v2.0.0", "v1.99.99");
  assertOrder("v1.0.1", "v1.0.0");
  assertOrder("v1.1.0", "v1.0.9");
  TEST_ASSERT_FALSE(isNewer("v1.0.0", "v1.0.0"));
}

void test_nothing_is_newer_than_or_from_a_development_build() {
  TEST_ASSERT_FALSE(isNewer("v9.0.0", "v1.0.0-dirty"));
  TEST_ASSERT_FALSE(isNewer("v9.0.0-dirty", "v1.0.0"));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_only_a_tag_is_a_release_version);
  RUN_TEST(test_newer_compares_numbers_not_text);
  RUN_TEST(test_nothing_is_newer_than_or_from_a_development_build);
  return UNITY_END();
}
