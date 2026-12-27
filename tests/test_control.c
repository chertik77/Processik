#include <errno.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include "control.h"
#include "test.h"

static pid_t start_child(void)
{
  pid_t pid = fork();

  if (pid == 0)
  {
    while (true)
    {
      pause();
    }
  }

  return pid;
}

static int wait_for_change(pid_t pid)
{
  int status = 0;

  CHECK_INT(waitpid(pid, &status, WUNTRACED | WCONTINUED), pid);
  return status;
}

static bool was_stopped(pid_t pid)
{
  int status = wait_for_change(pid);

  return WIFSTOPPED(status);
}

static bool was_continued(pid_t pid)
{
  int status = wait_for_change(pid);

  return WIFCONTINUED(status);
}

static void protects_system_processes_and_itself(void)
{
  CHECK(control_is_protected(-1));
  CHECK(control_is_protected(0));
  CHECK(control_is_protected(1));
  CHECK(control_is_protected(getpid()));
  CHECK(!control_is_protected(getppid()));
  CHECK_INT(control_send(getpid(), CONTROL_KILL), CONTROL_PROTECTED);
}

static void pauses_and_resumes_a_process(void)
{
  pid_t pid = start_child();

  CHECK_INT(control_send(pid, CONTROL_PAUSE), 0);
  CHECK(was_stopped(pid));
  CHECK_INT(control_send(pid, CONTROL_RESUME), 0);
  CHECK(was_continued(pid));
  CHECK_INT(control_send(pid, CONTROL_KILL), 0);

  int status = wait_for_change(pid);

  CHECK(WIFSIGNALED(status));
  CHECK_INT(WTERMSIG(status), SIGKILL);
}

static void terminates_a_paused_process(void)
{
  pid_t pid = start_child();
  int status = 0;

  CHECK_INT(control_send(pid, CONTROL_PAUSE), 0);
  CHECK(was_stopped(pid));
  CHECK_INT(control_send(pid, CONTROL_TERMINATE), 0);
  CHECK_INT(waitpid(pid, &status, 0), pid);
  CHECK(WIFSIGNALED(status));
  CHECK_INT(WTERMSIG(status), SIGTERM);
}

static void reports_a_missing_process(void)
{
  pid_t pid = start_child();

  CHECK_INT(control_send(pid, CONTROL_KILL), 0);
  CHECK_INT(waitpid(pid, NULL, 0), pid);
  CHECK_INT(control_send(pid, CONTROL_PAUSE), ESRCH);
}

static void sends_a_harmless_signal_for_an_unknown_action(void)
{
  pid_t pid = start_child();

  CHECK_INT(control_send(pid, CONTROL_PAUSE), 0);
  CHECK(was_stopped(pid));
  CHECK_INT(control_send(pid, (ControlAction)99), 0);
  CHECK(was_continued(pid));
  CHECK_INT(control_send(pid, CONTROL_KILL), 0);
  CHECK_INT(waitpid(pid, NULL, 0), pid);
}

static void names_every_signal(void)
{
  CHECK_TEXT(control_signal_name(CONTROL_PAUSE), "SIGSTOP");
  CHECK_TEXT(control_signal_name(CONTROL_RESUME), "SIGCONT");
  CHECK_TEXT(control_signal_name(CONTROL_TERMINATE), "SIGTERM");
  CHECK_TEXT(control_signal_name(CONTROL_KILL), "SIGKILL");
  CHECK_TEXT(control_signal_name((ControlAction)99), "SIGCONT");
}

int main(void)
{
  RUN(protects_system_processes_and_itself);
  RUN(pauses_and_resumes_a_process);
  RUN(terminates_a_paused_process);
  RUN(reports_a_missing_process);
  RUN(sends_a_harmless_signal_for_an_unknown_action);
  RUN(names_every_signal);
  return test_finish("control");
}
