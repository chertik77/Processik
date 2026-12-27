#include "arguments.h"

#include <getopt.h>
#include <stdio.h>
#include <string.h>

void arguments_split(Arguments *arguments, const char *line)
{
  char *save = NULL;

  snprintf(arguments->line, sizeof(arguments->line), "%s", line);
  arguments->argc = 0;

  char *argument = strtok_r(arguments->line, " ", &save);

  while (argument != NULL && arguments->argc < ARGUMENTS_MAX)
  {
    arguments->argv[arguments->argc] = argument;
    arguments->argc++;
    argument = strtok_r(NULL, " ", &save);
  }

  arguments->argv[arguments->argc] = NULL;
  optind = 0;
}
