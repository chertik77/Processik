#include <stdio.h>
#include <stdlib.h>

#include "cli.h"
#include "platform/platform.h"
#include "ui/app.h"

int main(int argc, char **argv)
{
  CliOptions options;
  CliAction action = cli_parse(argc, argv, &options);

  if (action == CLI_HELP)
  {
    cli_print_help(stdout);
    return EXIT_SUCCESS;
  }

  if (action == CLI_VERSION)
  {
    cli_print_version();
    return EXIT_SUCCESS;
  }

  if (action == CLI_ERROR)
  {
    fprintf(stderr, "Try 'processik --help' for more information.\n");
    return CLI_EXIT_USAGE;
  }

  if (platform_init() != 0)
  {
    fprintf(stderr, "processik: failed to initialise the platform\n");
    return EXIT_FAILURE;
  }

  if (app_run(options.sort_key) != 0)
  {
    fprintf(stderr, "processik: failed to open the terminal\n");
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
