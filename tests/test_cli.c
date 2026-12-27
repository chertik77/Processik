#include <unity.h>

#include "cli.h"
#include "support/arguments.h"
#include "support/assertions.h"
#include "support/capture.h"

static CliAction parse(const char *line, CliOptions *options)
{
  Arguments arguments;

  arguments_split(&arguments, line);
  return cli_parse(arguments.argc, arguments.argv, options);
}

static void expect_error(const char *line, const char *message)
{
  CliOptions options;

  capture_start(stderr);

  CliAction action = parse(line, &options);
  const char *text = capture_stop();

  TEST_ASSERT_EQUAL_INT(CLI_ERROR, action);
  ASSERT_CONTAINS(message, text);
}

static void runs_with_defaults(void)
{
  CliOptions options;

  TEST_ASSERT_EQUAL_INT(CLI_RUN, parse("processik", &options));
  TEST_ASSERT_EQUAL_INT(SORT_CPU, options.sort_key);
  TEST_ASSERT_FALSE(options.once);
}

static void reads_short_options(void)
{
  CliOptions options;

  TEST_ASSERT_EQUAL_INT(CLI_RUN, parse("processik -o -s memory", &options));
  TEST_ASSERT_EQUAL_INT(SORT_MEMORY, options.sort_key);
  TEST_ASSERT_TRUE(options.once);
  TEST_ASSERT_EQUAL_INT(CLI_HELP, parse("processik -h", &options));
  TEST_ASSERT_EQUAL_INT(CLI_VERSION, parse("processik -V", &options));
}

static void reads_long_options(void)
{
  CliOptions options;

  TEST_ASSERT_EQUAL_INT(CLI_RUN,
                        parse("processik --once --sort=name", &options));
  TEST_ASSERT_EQUAL_INT(SORT_NAME, options.sort_key);
  TEST_ASSERT_TRUE(options.once);
  TEST_ASSERT_EQUAL_INT(CLI_HELP, parse("processik --help", &options));
  TEST_ASSERT_EQUAL_INT(CLI_VERSION, parse("processik --version", &options));
}

static void rejects_bad_usage(void)
{
  expect_error("processik --sort size", "invalid sort key 'size'");
  expect_error("processik --sort", "sort");
  expect_error("processik --bogus", "bogus");
  expect_error("processik extra", "unexpected argument 'extra'");
}

static void prints_every_option_in_the_help(void)
{
  capture_start(stdout);
  cli_print_help(stdout);

  const char *text = capture_stop();

  ASSERT_CONTAINS("Usage: processik [options]", text);
  ASSERT_CONTAINS("--sort", text);
  ASSERT_CONTAINS("--once", text);
  ASSERT_CONTAINS("--help", text);
  ASSERT_CONTAINS("--version", text);
}

static void prints_the_version(void)
{
  capture_start(stdout);
  cli_print_version();
  TEST_ASSERT_EQUAL_STRING("processik " PROCESSIK_VERSION "\n", capture_stop());
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(runs_with_defaults);
  RUN_TEST(reads_short_options);
  RUN_TEST(reads_long_options);
  RUN_TEST(rejects_bad_usage);
  RUN_TEST(prints_every_option_in_the_help);
  RUN_TEST(prints_the_version);
  return UNITY_END();
}
