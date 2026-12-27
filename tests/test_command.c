#include <unity.h>

#include "command.h"

#define JOIN(arguments, max_count, out)                                        \
  command_join(arguments, sizeof(arguments), max_count, out, sizeof(out))

static void joins_arguments_with_spaces(void)
{
  char out[64];

  TEST_ASSERT_EQUAL_INT(4, JOIN("node\0server.js\0--port\0003000", -1, out));
  TEST_ASSERT_EQUAL_STRING("node server.js --port 3000", out);
}

static void skips_padding_between_arguments(void)
{
  char out[64];

  TEST_ASSERT_EQUAL_INT(2, JOIN("\0\0\0ls\0\0-l", -1, out));
  TEST_ASSERT_EQUAL_STRING("ls -l", out);
}

static void stops_after_the_given_count(void)
{
  char out[64];

  TEST_ASSERT_EQUAL_INT(2, JOIN("ls\0-l\0HOME=/root", 2, out));
  TEST_ASSERT_EQUAL_STRING("ls -l", out);
  TEST_ASSERT_EQUAL_INT(0, JOIN("ls\0-l", 0, out));
  TEST_ASSERT_EQUAL_STRING("", out);
}

static void reads_an_argument_without_a_terminator(void)
{
  char out[64];
  const char arguments[2] = {'l', 's'};

  TEST_ASSERT_EQUAL_INT(
      1, command_join(arguments, sizeof(arguments), -1, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("ls", out);
}

static void cuts_a_command_that_does_not_fit(void)
{
  char exact[6];
  char middle[8];

  TEST_ASSERT_EQUAL_INT(2, JOIN("abcde\0fgh", -1, exact));
  TEST_ASSERT_EQUAL_STRING("abcde", exact);
  TEST_ASSERT_EQUAL_INT(2, JOIN("abcde\0fgh", -1, middle));
  TEST_ASSERT_EQUAL_STRING("abcde f", middle);
}

static void handles_empty_input_and_output(void)
{
  char out[4] = "abc";

  TEST_ASSERT_EQUAL_INT(0, command_join("", 0, -1, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("", out);
  TEST_ASSERT_EQUAL_INT(0, command_join("ls", 2, -1, out, 0));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(joins_arguments_with_spaces);
  RUN_TEST(skips_padding_between_arguments);
  RUN_TEST(stops_after_the_given_count);
  RUN_TEST(reads_an_argument_without_a_terminator);
  RUN_TEST(cuts_a_command_that_does_not_fit);
  RUN_TEST(handles_empty_input_and_output);
  return UNITY_END();
}
