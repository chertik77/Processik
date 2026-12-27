#include "child.h"

#include <signal.h>
#include <stdbool.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t child;

pid_t child_start(void)
{
  child = fork();

  if (child == 0)
  {
    while (true)
    {
      pause();
    }
  }

  return child;
}

void child_end(void)
{
  if (child > 0 && waitpid(child, NULL, WNOHANG) == 0)
  {
    kill(child, SIGKILL);
    waitpid(child, NULL, 0);
  }

  child = 0;
}
