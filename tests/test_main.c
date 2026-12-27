#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <unity.h>

#include "support/arguments.h"
#include "support/assertions.h"
#include "support/capture.h"

static int terminal;

#define isatty(fd) (terminal)
#define main       processik_main

static int processik_main(int argc, char **argv);

#include "../src/main.c"

#undef main

static int init_result;
static int app_result;
static int app_runs;
static SortKey app_sort_key;
static int list_calls;
static int failing_list_call;
static long slept_ms;
static unsigned long long now_ns;

int platform_init(void)
{
  return init_result;
}

int platform_list_processes(ProcessList *list)
{
  list_calls++;

  if (list_calls == failing_list_call)
  {
    return -1;
  }

  list->items = calloc(2, sizeof(Process));

  if (list->items == NULL)
  {
    return -1;
  }

  list->count = 2;

  for (int i = 0; i < 2; i++)
  {
    Process *process = &list->items[i];

    process->pid = 10 + i;
    process->has_usage = true;
    process->cpu_time_ns = 250000000ULL * list_calls * (i + 1);
    process->memory_bytes = 4096;
    snprintf(process->name, sizeof(process->name), i == 0 ? "calm" : "busy");
  }

  return 0;
}

unsigned long long clock_now_ns(void)
{
  return now_ns;
}

void clock_sleep_ms(long milliseconds)
{
  slept_ms = milliseconds;
  now_ns += (unsigned long long)milliseconds * 1000000;
}

int app_run(SortKey sort_key)
{
  app_runs++;
  app_sort_key = sort_key;
  return app_result;
}

static void reset(void)
{
  terminal = 1;
  init_result = 0;
  app_result = 0;
  app_runs = 0;
  list_calls = 0;
  failing_list_call = 0;
  slept_ms = 0;
}

static int run(const char *line)
{
  Arguments arguments;

  arguments_split(&arguments, line);
  return processik_main(arguments.argc, arguments.argv);
}

static void expect_output(const char *line, FILE *stream, int status,
                          const char *part)
{
  capture_start(stream);

  int actual = run(line);
  const char *text = capture_stop();

  TEST_ASSERT_EQUAL_INT(status, actual);
  ASSERT_CONTAINS(part, text);
}

static void prints_help_and_version(void)
{
  reset();
  expect_output("processik --help", stdout, EXIT_SUCCESS, "Usage: processik");
  expect_output("processik --version", stdout, EXIT_SUCCESS, "processik ");
  TEST_ASSERT_EQUAL_INT(0, app_runs);
}

static void points_to_the_help_on_bad_usage(void)
{
  reset();
  expect_output("processik extra", stderr, CLI_EXIT_USAGE,
                "Try 'processik --help'");
}

static void fails_without_a_platform(void)
{
  reset();
  init_result = -1;
  expect_output("processik", stderr, EXIT_FAILURE,
                "failed to initialise the platform");
}

static void opens_the_view_in_a_terminal(void)
{
  reset();
  TEST_ASSERT_EQUAL_INT(EXIT_SUCCESS, run("processik --sort name"));
  TEST_ASSERT_EQUAL_INT(1, app_runs);
  TEST_ASSERT_EQUAL_INT(SORT_NAME, app_sort_key);
}

static void fails_when_the_terminal_does_not_open(void)
{
  reset();
  app_result = -1;
  expect_output("processik", stderr, EXIT_FAILURE,
                "failed to open the terminal");
}

static void prints_a_snapshot_when_piped(void)
{
  reset();
  terminal = 0;
  expect_output("processik", stdout, EXIT_SUCCESS,
                "     11    50.0      4.0K  busy\n"
                "     10    25.0      4.0K  calm\n"
                "2 processes\n");
  TEST_ASSERT_EQUAL_INT(0, app_runs);
  TEST_ASSERT_EQUAL_INT(1000, slept_ms);
}

static void prints_a_snapshot_when_asked(void)
{
  reset();
  expect_output("processik --once --sort pid", stdout, EXIT_SUCCESS,
                "     10    25.0      4.0K  calm\n"
                "     11    50.0      4.0K  busy\n");
  TEST_ASSERT_EQUAL_INT(0, app_runs);
}

static void fails_when_processes_cannot_be_listed(void)
{
  reset();
  failing_list_call = 1;
  expect_output("processik --once", stderr, EXIT_FAILURE,
                "failed to list processes");
  reset();
  failing_list_call = 2;
  expect_output("processik --once", stderr, EXIT_FAILURE,
                "failed to list processes");
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(prints_help_and_version);
  RUN_TEST(points_to_the_help_on_bad_usage);
  RUN_TEST(fails_without_a_platform);
  RUN_TEST(opens_the_view_in_a_terminal);
  RUN_TEST(fails_when_the_terminal_does_not_open);
  RUN_TEST(prints_a_snapshot_when_piped);
  RUN_TEST(prints_a_snapshot_when_asked);
  RUN_TEST(fails_when_processes_cannot_be_listed);
  return UNITY_END();
}
