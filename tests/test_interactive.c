#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <unity.h>

#ifdef __APPLE__
#include <util.h>
#else
#include <pty.h>
#endif

#include "clock.h"

#define TIMEOUT_NS 15000000000ULL

static char output[1024 * 1024];
static size_t output_length;
static size_t output_seen;

static bool read_more(int terminal)
{
  struct pollfd ready = {.fd = terminal, .events = POLLIN};

  if (poll(&ready, 1, 100) <= 0)
  {
    return true;
  }

  ssize_t count = read(terminal, output + output_length,
                       sizeof(output) - 1 - output_length);

  if (count <= 0)
  {
    return false;
  }

  output_length += (size_t)count;
  output[output_length] = '\0';
  return true;
}

static bool wait_for(int terminal, const char *text)
{
  unsigned long long deadline = clock_now_ns() + TIMEOUT_NS;
  bool open = true;

  while (open && clock_now_ns() < deadline)
  {
    const char *found = strstr(output + output_seen, text);

    if (found != NULL)
    {
      output_seen = (size_t)(found - output) + strlen(text);
      return true;
    }

    open = read_more(terminal);
  }

  return strstr(output + output_seen, text) != NULL;
}

static bool wait_for_exit(int terminal)
{
  unsigned long long deadline = clock_now_ns() + TIMEOUT_NS;

  while (clock_now_ns() < deadline)
  {
    if (!read_more(terminal))
    {
      return true;
    }
  }

  return false;
}

static void press(int terminal, const char *keys)
{
  TEST_ASSERT_EQUAL_INT(strlen(keys), write(terminal, keys, strlen(keys)));
}

static void discard(int fd)
{
  int nowhere = open("/dev/null", O_WRONLY);

  if (nowhere >= 0)
  {
    dup2(nowhere, fd);
    close(nowhere);
  }
}

static pid_t start(int *terminal, bool piped)
{
  struct winsize size = {.ws_row = 40, .ws_col = 120};
  pid_t pid = forkpty(terminal, NULL, NULL, &size);

  if (pid == 0)
  {
    if (piped)
    {
      discard(STDOUT_FILENO);
    }

    setenv("TERM", "xterm-256color", 1);
    execl(PROCESSIK_BIN, PROCESSIK_BIN, (char *)NULL);
    _exit(127);
  }

  output_length = 0;
  output_seen = 0;
  output[0] = '\0';
  TEST_ASSERT_GREATER_THAN(0, pid);
  return pid;
}

static void expect_clean_exit(pid_t pid, int terminal)
{
  int status = 0;

  TEST_ASSERT_TRUE(wait_for(terminal, "\x1b[?1049l"));

  bool exited = wait_for_exit(terminal);

  if (!exited)
  {
    kill(pid, SIGKILL);
  }

  TEST_ASSERT_EQUAL_INT(pid, waitpid(pid, &status, 0));
  TEST_ASSERT_TRUE(exited);
  TEST_ASSERT_TRUE(WIFEXITED(status));
  TEST_ASSERT_EQUAL_INT(EXIT_SUCCESS, WEXITSTATUS(status));
  close(terminal);
}

static void runs_in_a_real_terminal(void)
{
  int terminal = -1;
  pid_t pid = start(&terminal, false);

  TEST_ASSERT_TRUE(wait_for(terminal, "sorted by CPU"));
  press(terminal, "s");
  TEST_ASSERT_TRUE(wait_for(terminal, "Sort by"));
  press(terminal, "m");
  TEST_ASSERT_TRUE(wait_for(terminal, "details"));
  press(terminal, "\r");
  TEST_ASSERT_TRUE(wait_for(terminal, "close"));
  press(terminal, "qq");
  expect_clean_exit(pid, terminal);
}

static void shows_the_view_when_the_output_is_piped(void)
{
  int terminal = -1;
  pid_t pid = start(&terminal, true);

  TEST_ASSERT_TRUE(wait_for(terminal, "sorted by CPU"));
  press(terminal, "q");
  expect_clean_exit(pid, terminal);
}

static void restores_the_terminal_when_stopped(void)
{
  const int signals[] = {SIGTERM, SIGHUP, SIGINT, SIGQUIT};

  for (int i = 0; i < 4; i++)
  {
    int terminal = -1;
    pid_t pid = start(&terminal, false);

    TEST_ASSERT_TRUE(wait_for(terminal, "sorted by CPU"));
    TEST_ASSERT_EQUAL_INT(0, kill(pid, signals[i]));
    expect_clean_exit(pid, terminal);
  }
}

static void fails_without_a_terminal(void)
{
  int status = 0;
  pid_t pid = fork();

  if (pid == 0)
  {
    setsid();
    discard(STDERR_FILENO);
    execl(PROCESSIK_BIN, PROCESSIK_BIN, (char *)NULL);
    _exit(127);
  }

  TEST_ASSERT_EQUAL_INT(pid, waitpid(pid, &status, 0));
  TEST_ASSERT_TRUE(WIFEXITED(status));
  TEST_ASSERT_EQUAL_INT(EXIT_FAILURE, WEXITSTATUS(status));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(runs_in_a_real_terminal);
  RUN_TEST(shows_the_view_when_the_output_is_piped);
  RUN_TEST(restores_the_terminal_when_stopped);
  RUN_TEST(fails_without_a_terminal);
  return UNITY_END();
}
