#include <unity.h>

#include <string>

#include "update/manifest.h"

static const char* const HASH = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

static std::string manifest(const std::string& version, const std::string& size,
                            const std::string& sha256) {
  return "{\"version\":" + version + ",\"size\":" + size + ",\"sha256\":" + sha256 + "}\n";
}

void setUp() {}

void tearDown() {}

void test_reads_what_release_sh_writes() {
  const auto read =
      parseManifest(manifest("\"v1.2.3\"", "1700000", std::string("\"") + HASH + "\""));

  TEST_ASSERT_TRUE(read.has_value());
  TEST_ASSERT_EQUAL_STRING("v1.2.3", read->version.c_str());
  TEST_ASSERT_EQUAL(1700000, read->size);
  TEST_ASSERT_EQUAL_STRING(HASH, read->sha256.c_str());
}

void test_refuses_anything_else() {
  const std::string good = std::string("\"") + HASH + "\"";
  for (const std::string& document :
       {std::string("not JSON"), std::string("[]"), std::string("{}"),
        manifest("\"1.2.3\"", "5", good), manifest("123", "5", good),
        manifest("\"v1.2.3\"", "0", good), manifest("\"v1.2.3\"", "-5", good),
        manifest("\"v1.2.3\"", "\"5\"", good), manifest("\"v1.2.3\"", "1.5", good),
        manifest("\"v1.2.3\"", "5", "\"abc\""),
        manifest("\"v1.2.3\"", "5", "\"" + std::string(64, 'g') + "\""),
        manifest("\"v1.2.3\"", "5", "7")}) {
    TEST_ASSERT_FALSE_MESSAGE(parseManifest(document).has_value(), document.c_str());
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_reads_what_release_sh_writes);
  RUN_TEST(test_refuses_anything_else);
  return UNITY_END();
}
