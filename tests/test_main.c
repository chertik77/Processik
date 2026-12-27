#include <stdio.h>
#include <stdlib.h>
#include <unity.h>

#include "support/arguments.h"
#include "support/assertions.h"
#include "support/capture.h"

#define main processik_main

static int processik_main(int argc, char **argv);

#include "../src/main.c"

#undef main

static int init_result;
static int app_result;
static int app_runs;
static SortKey app_sort_key;

int platform_init(void)
{
  return init_result;
}

int app_run(SortKey sort_key)
{
  app_runs++;
  app_sort_key = sort_key;
  return app_result;
}

static void reset(void)
{
  init_result = 0;
  app_result = 0;
  app_runs = 0;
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

static void opens_the_view(void)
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

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(prints_help_and_version);
  RUN_TEST(points_to_the_help_on_bad_usage);
  RUN_TEST(fails_without_a_platform);
  RUN_TEST(opens_the_view);
  RUN_TEST(fails_when_the_terminal_does_not_open);
  return UNITY_END();
}
