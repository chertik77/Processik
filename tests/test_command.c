#include "command.h"
#include "test.h"

#define JOIN(arguments, max_count, out)                                        \
  command_join(arguments, sizeof(arguments), max_count, out, sizeof(out))

static void joins_arguments_with_spaces(void)
{
  char out[64];

  CHECK_INT(JOIN("node\0server.js\0--port\0003000", -1, out), 4);
  CHECK_TEXT(out, "node server.js --port 3000");
}

static void skips_padding_between_arguments(void)
{
  char out[64];

  CHECK_INT(JOIN("\0\0\0ls\0\0-l", -1, out), 2);
  CHECK_TEXT(out, "ls -l");
}

static void stops_after_the_given_count(void)
{
  char out[64];

  CHECK_INT(JOIN("ls\0-l\0HOME=/root", 2, out), 2);
  CHECK_TEXT(out, "ls -l");
  CHECK_INT(JOIN("ls\0-l", 0, out), 0);
  CHECK_TEXT(out, "");
}

static void reads_an_argument_without_a_terminator(void)
{
  char out[64];
  const char arguments[2] = {'l', 's'};

  CHECK_INT(command_join(arguments, sizeof(arguments), -1, out, sizeof(out)),
            1);
  CHECK_TEXT(out, "ls");
}

static void cuts_a_command_that_does_not_fit(void)
{
  char exact[6];
  char middle[8];

  CHECK_INT(JOIN("abcde\0fgh", -1, exact), 2);
  CHECK_TEXT(exact, "abcde");
  CHECK_INT(JOIN("abcde\0fgh", -1, middle), 2);
  CHECK_TEXT(middle, "abcde f");
}

static void handles_empty_input_and_output(void)
{
  char out[4] = "abc";

  CHECK_INT(command_join("", 0, -1, out, sizeof(out)), 0);
  CHECK_TEXT(out, "");
  CHECK_INT(command_join("ls", 2, -1, out, 0), 0);
}

int main(void)
{
  RUN(joins_arguments_with_spaces);
  RUN(skips_padding_between_arguments);
  RUN(stops_after_the_given_count);
  RUN(reads_an_argument_without_a_terminator);
  RUN(cuts_a_command_that_does_not_fit);
  RUN(handles_empty_input_and_output);
  return test_finish("command");
}
