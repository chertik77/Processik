#include "cli.h"
#include "support/arguments.h"
#include "support/capture.h"
#include "test.h"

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

  CHECK_INT(action, CLI_ERROR);
  CHECK_CONTAINS(text, message);
}

static void runs_with_defaults(void)
{
  CliOptions options;

  CHECK_INT(parse("processik", &options), CLI_RUN);
  CHECK_INT(options.sort_key, SORT_CPU);
  CHECK(!options.once);
}

static void reads_short_options(void)
{
  CliOptions options;

  CHECK_INT(parse("processik -o -s memory", &options), CLI_RUN);
  CHECK_INT(options.sort_key, SORT_MEMORY);
  CHECK(options.once);
  CHECK_INT(parse("processik -h", &options), CLI_HELP);
  CHECK_INT(parse("processik -V", &options), CLI_VERSION);
}

static void reads_long_options(void)
{
  CliOptions options;

  CHECK_INT(parse("processik --once --sort=name", &options), CLI_RUN);
  CHECK_INT(options.sort_key, SORT_NAME);
  CHECK(options.once);
  CHECK_INT(parse("processik --help", &options), CLI_HELP);
  CHECK_INT(parse("processik --version", &options), CLI_VERSION);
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

  CHECK_CONTAINS(text, "Usage: processik [options]");
  CHECK_CONTAINS(text, "--sort");
  CHECK_CONTAINS(text, "--once");
  CHECK_CONTAINS(text, "--help");
  CHECK_CONTAINS(text, "--version");
}

static void prints_the_version(void)
{
  capture_start(stdout);
  cli_print_version();
  CHECK_TEXT(capture_stop(), "processik " PROCESSIK_VERSION "\n");
}

int main(void)
{
  RUN(runs_with_defaults);
  RUN(reads_short_options);
  RUN(reads_long_options);
  RUN(rejects_bad_usage);
  RUN(prints_every_option_in_the_help);
  RUN(prints_the_version);
  return test_finish("cli");
}
