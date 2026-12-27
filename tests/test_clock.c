#include "clock.h"
#include "test.h"

static void never_goes_back(void)
{
  unsigned long long first = clock_now_ns();
  unsigned long long second = clock_now_ns();

  CHECK(first > 0);
  CHECK(second >= first);
}

static void sleeps_for_at_least_the_given_time(void)
{
  unsigned long long started = clock_now_ns();

  clock_sleep_ms(20);
  CHECK(clock_now_ns() - started >= 20000000ULL);
}

int main(void)
{
  RUN(never_goes_back);
  RUN(sleeps_for_at_least_the_given_time);
  return test_finish("clock");
}
