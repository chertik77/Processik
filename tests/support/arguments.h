#ifndef PROCESSIK_TEST_ARGUMENTS_H
#define PROCESSIK_TEST_ARGUMENTS_H

#define ARGUMENTS_MAX 8

typedef struct Arguments
{
  char line[128];
  char *argv[ARGUMENTS_MAX + 1];
  int argc;
} Arguments;

void arguments_split(Arguments *arguments, const char *line);

#endif
