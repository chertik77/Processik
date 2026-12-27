#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef __APPLE__
#include <util.h>
#else
#include <pty.h>
#endif

#include "clock.h"
#include "test.h"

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
  CHECK_INT(write(terminal, keys, strlen(keys)), (long long)strlen(keys));
}

static void runs_in_a_real_terminal(void)
{
  struct winsize size = {.ws_row = 40, .ws_col = 120};
  int terminal = -1;
  int status = 0;
  pid_t pid = forkpty(&terminal, NULL, NULL, &size);

  if (pid == 0)
  {
    setenv("TERM", "xterm-256color", 1);
    execl(PROCESSIK_BIN, PROCESSIK_BIN, (char *)NULL);
    _exit(127);
  }

  CHECK(pid > 0);
  CHECK(wait_for(terminal, "sampling"));
  CHECK(wait_for(terminal, "sorted by CPU"));
  press(terminal, "s");
  CHECK(wait_for(terminal, "memory"));
  press(terminal, "\r");
  CHECK(wait_for(terminal, "close"));
  press(terminal, "qq");

  CHECK(wait_for(terminal, "\x1b[?1049l"));

  if (!wait_for_exit(terminal))
  {
    CHECK(false);
    kill(pid, SIGKILL);
  }

  CHECK_INT(waitpid(pid, &status, 0), pid);
  CHECK(WIFEXITED(status));
  CHECK_INT(WEXITSTATUS(status), EXIT_SUCCESS);
  close(terminal);
}

int main(void)
{
  RUN(runs_in_a_real_terminal);
  return test_finish("interactive");
}
