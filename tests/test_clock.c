#include <unity.h>

#include "clock.h"

static void never_goes_back(void)
{
  unsigned long long first = clock_now_ns();
  unsigned long long second = clock_now_ns();

  TEST_ASSERT_GREATER_THAN_UINT64(0, first);
  TEST_ASSERT_GREATER_OR_EQUAL_UINT64(first, second);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(never_goes_back);
  return UNITY_END();
}
