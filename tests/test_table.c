#include <stdbool.h>
#include <stdio.h>
#include <unity.h>

#include "support/capture.h"
#include "table.h"

static const char *print(Process *items, int count)
{
  ProcessList list = {items, count};

  capture_start(stdout);
  table_print(&list);
  return capture_stop();
}

static void prints_one_row_per_process(void)
{
  Process items[2] = {
      {
          .pid = 1490,
          .name = "Safari",
          .has_usage = true,
          .memory_bytes = 1536ULL * 1024,
          .has_cpu_percent = true,
          .cpu_percent = 24.84,
      },
      {.pid = 1, .name = "launchd"},
  };

  TEST_ASSERT_EQUAL_STRING("    PID    CPU%    MEMORY  NAME\n"
                           "   1490    24.8      1.5M  Safari\n"
                           "      1       -         -  launchd\n"
                           "2 processes\n",
                           print(items, 2));
}

static void prints_only_the_header_for_an_empty_list(void)
{
  TEST_ASSERT_EQUAL_STRING("    PID    CPU%    MEMORY  NAME\n"
                           "0 processes\n",
                           print(NULL, 0));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(prints_one_row_per_process);
  RUN_TEST(prints_only_the_header_for_an_empty_list);
  return UNITY_END();
}
