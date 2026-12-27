#include "system.h"
#include "test.h"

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
  CHECK_NUMBER(percent(100, 1000, 150, 1200), 25.0);
  CHECK_NUMBER(percent(0, 0, 80, 80), 100.0);
  CHECK_NUMBER(percent(100, 1000, 100, 1200), 0.0);
}

static void reports_zero_when_no_time_passed(void)
{
  CHECK_NUMBER(percent(100, 1000, 100, 1000), 0.0);
}

static void reports_zero_when_counters_go_back(void)
{
  CHECK_NUMBER(percent(100, 1000, 150, 900), 0.0);
  CHECK_NUMBER(percent(100, 1000, 50, 1200), 0.0);
}

int main(void)
{
  RUN(divides_busy_by_total_ticks);
  RUN(reports_zero_when_no_time_passed);
  RUN(reports_zero_when_counters_go_back);
  return test_finish("system");
}
