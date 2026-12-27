#include "assertions.h"

#include <stdio.h>
#include <string.h>
#include <unity.h>

void assert_contains(const char *part, const char *text, int line)
{
  if (strstr(text, part) != NULL)
  {
    return;
  }

  char message[256];

  snprintf(message, sizeof(message), "missing \"%s\"", part);
  fprintf(stderr, "%s\n", text);
  UNITY_TEST_FAIL(line, message);
}
