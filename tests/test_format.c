#include <unity.h>

#include "format.h"

static const char *format(unsigned long long bytes)
{
  static char text[16];

  format_bytes(bytes, text, sizeof(text));
  return text;
}

static void shows_small_sizes_in_bytes(void)
{
  TEST_ASSERT_EQUAL_STRING("0B", format(0));
  TEST_ASSERT_EQUAL_STRING("1023B", format(1023));
}

static void picks_the_largest_fitting_unit(void)
{
  TEST_ASSERT_EQUAL_STRING("1.0K", format(1024));
  TEST_ASSERT_EQUAL_STRING("1.5K", format(1536));
  TEST_ASSERT_EQUAL_STRING("1.0M", format(1024ULL * 1024));
  TEST_ASSERT_EQUAL_STRING("1.5G", format(1024ULL * 1024 * 1024 * 3 / 2));
  TEST_ASSERT_EQUAL_STRING("1.0T", format(1024ULL * 1024 * 1024 * 1024));
}

static void stops_at_terabytes(void)
{
  TEST_ASSERT_EQUAL_STRING("2048.0T",
                           format(1024ULL * 1024 * 1024 * 1024 * 2048));
}

static void never_writes_past_the_buffer(void)
{
  char text[4] = "abc";

  format_bytes(1023, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("102", text);
}

static void expect_percent(const char *expected, double percent)
{
  char text[16];

  format_percent(percent, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING(expected, text);
}

static void shortens_large_percentages(void)
{
  expect_percent("0.0%", 0.0);
  expect_percent("100.0%", 100.0);
  expect_percent("999.9%", 999.94);
  expect_percent("1000%", 999.96);
  expect_percent("12800%", 12800.0);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(shows_small_sizes_in_bytes);
  RUN_TEST(picks_the_largest_fitting_unit);
  RUN_TEST(stops_at_terabytes);
  RUN_TEST(never_writes_past_the_buffer);
  RUN_TEST(shortens_large_percentages);
  return UNITY_END();
}
