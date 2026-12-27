#include <unity.h>

#include "system.h"

static double percent(unsigned long long busy_before,
                      unsigned long long total_before,
                      unsigned long long busy_after,
                      unsigned long long total_after)
{
  SystemStats before = {
      .cpu_busy_ticks = busy_before,
      .cpu_total_ticks = total_before,
  };
  SystemStats after = {
      .cpu_busy_ticks = busy_after,
      .cpu_total_ticks = total_after,
  };

  return system_cpu_percent(&before, &after);
}

static void divides_busy_by_total_ticks(void)
{
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 25.0, percent(100, 1000, 150, 1200));
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 100.0, percent(0, 0, 80, 80));
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 0.0, percent(100, 1000, 100, 1200));
}

static void reports_zero_when_no_time_passed(void)
{
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 0.0, percent(100, 1000, 100, 1000));
}

static void reports_zero_when_counters_go_back(void)
{
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 0.0, percent(100, 1000, 150, 900));
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 0.0, percent(100, 1000, 50, 1200));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(divides_busy_by_total_ticks);
  RUN_TEST(reports_zero_when_no_time_passed);
  RUN_TEST(reports_zero_when_counters_go_back);
  return UNITY_END();
}
