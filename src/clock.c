#include "clock.h"

#include <time.h>

unsigned long long clock_now_ns(void)
{
  struct timespec now;

  clock_gettime(CLOCK_MONOTONIC, &now);
  return (now.tv_sec * 1000000000ULL) + now.tv_nsec;
}
