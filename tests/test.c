#include "test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *current_test = "";
static int test_count;
static int check_count;
static int failure_count;

static bool record(bool passed, const char *file, int line)
{
  check_count++;

  if (!passed)
  {
    failure_count++;
    fprintf(stderr, "FAIL %s:%d in %s\n", file, line, current_test);
  }

  return passed;
}

void test_run(const char *name, void (*test)(void))
{
  current_test = name;
  test_count++;
  test();
}

void test_check(bool passed, const char *what, const char *file, int line)
{
  if (!record(passed, file, line))
  {
    fprintf(stderr, "     %s is false\n", what);
  }
}

void test_check_int(long long actual, long long expected, const char *what,
                    const char *file, int line)
{
  if (!record(actual == expected, file, line))
  {
    fprintf(stderr, "     %s is %lld, expected %lld\n", what, actual, expected);
  }
}

void test_check_number(double actual, double expected, const char *what,
                       const char *file, int line)
{
  if (!record(fabs(actual - expected) < 0.001, file, line))
  {
    fprintf(stderr, "     %s is %f, expected %f\n", what, actual, expected);
  }
}

void test_check_text(const char *actual, const char *expected, const char *what,
                     const char *file, int line)
{
  if (!record(strcmp(actual, expected) == 0, file, line))
  {
    fprintf(stderr, "     %s is \"%s\", expected \"%s\"\n", what, actual,
            expected);
  }
}

void test_check_contains(const char *text, const char *part, const char *file,
                         int line)
{
  if (!record(strstr(text, part) != NULL, file, line))
  {
    fprintf(stderr, "     \"%s\" is missing from:\n%s\n", part, text);
  }
}

int test_finish(const char *suite)
{
  printf("%-12s %3d tests  %4d checks  %s\n", suite, test_count, check_count,
         failure_count == 0 ? "ok" : "FAILED");
  return failure_count == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
