#include <unity.h>

#include "clock.h"

static void never_goes_back(void)
{
  unsigned long long first = clock_now_ns();
  unsigned long long second = clock_now_ns();

  TEST_ASSERT_GREATER_THAN_UINT64(0, first);
  TEST_ASSERT_GREATER_OR_EQUAL_UINT64(first, second);
}

static void sleeps_for_at_least_the_given_time(void)
{
  unsigned long long started = clock_now_ns();

  clock_sleep_ms(20);
  TEST_ASSERT_GREATER_OR_EQUAL_UINT64(20000000ULL, clock_now_ns() - started);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(never_goes_back);
  RUN_TEST(sleeps_for_at_least_the_given_time);
  return UNITY_END();
}
