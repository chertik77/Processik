#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <sys/wait.h>
#include <unistd.h>
#include <unity.h>

#include "control.h"
#include "support/child.h"

static pid_t pid;

void setUp(void)
{
  pid = child_start();
}

void tearDown(void)
{
  child_end();
}

static int wait_for_change(void)
{
  int status = 0;

  TEST_ASSERT_EQUAL_INT(pid, waitpid(pid, &status, WUNTRACED | WCONTINUED));
  return status;
}

static bool was_stopped(void)
{
  int status = wait_for_change();

  return WIFSTOPPED(status);
}

static bool was_continued(void)
{
  int status = wait_for_change();

  return WIFCONTINUED(status);
}

static void protects_system_processes_and_itself(void)
{
  TEST_ASSERT_TRUE(control_is_protected(-1));
  TEST_ASSERT_TRUE(control_is_protected(0));
  TEST_ASSERT_TRUE(control_is_protected(1));
  TEST_ASSERT_TRUE(control_is_protected(getpid()));
  TEST_ASSERT_FALSE(control_is_protected(getppid()));
  TEST_ASSERT_EQUAL_INT(CONTROL_PROTECTED,
                        control_send(getpid(), CONTROL_KILL));
}

static void pauses_and_resumes_a_process(void)
{
  TEST_ASSERT_EQUAL_INT(0, control_send(pid, CONTROL_PAUSE));
  TEST_ASSERT_TRUE(was_stopped());
  TEST_ASSERT_EQUAL_INT(0, control_send(pid, CONTROL_RESUME));
  TEST_ASSERT_TRUE(was_continued());
  TEST_ASSERT_EQUAL_INT(0, control_send(pid, CONTROL_KILL));

  int status = wait_for_change();

  TEST_ASSERT_TRUE(WIFSIGNALED(status));
  TEST_ASSERT_EQUAL_INT(SIGKILL, WTERMSIG(status));
}

static void terminates_a_paused_process(void)
{
  int status = 0;

  TEST_ASSERT_EQUAL_INT(0, control_send(pid, CONTROL_PAUSE));
  TEST_ASSERT_TRUE(was_stopped());
  TEST_ASSERT_EQUAL_INT(0, control_send(pid, CONTROL_TERMINATE));
  TEST_ASSERT_EQUAL_INT(pid, waitpid(pid, &status, 0));
  TEST_ASSERT_TRUE(WIFSIGNALED(status));
  TEST_ASSERT_EQUAL_INT(SIGTERM, WTERMSIG(status));
}

static void reports_a_missing_process(void)
{
  TEST_ASSERT_EQUAL_INT(0, control_send(pid, CONTROL_KILL));
  TEST_ASSERT_EQUAL_INT(pid, waitpid(pid, NULL, 0));
  TEST_ASSERT_EQUAL_INT(ESRCH, control_send(pid, CONTROL_PAUSE));
}

static void sends_a_harmless_signal_for_an_unknown_action(void)
{
  TEST_ASSERT_EQUAL_INT(0, control_send(pid, CONTROL_PAUSE));
  TEST_ASSERT_TRUE(was_stopped());
  TEST_ASSERT_EQUAL_INT(0, control_send(pid, (ControlAction)99));
  TEST_ASSERT_TRUE(was_continued());
  TEST_ASSERT_EQUAL_INT(0, control_send(pid, CONTROL_KILL));
  TEST_ASSERT_EQUAL_INT(pid, waitpid(pid, NULL, 0));
}

static void names_every_signal(void)
{
  TEST_ASSERT_EQUAL_STRING("SIGSTOP", control_signal_name(CONTROL_PAUSE));
  TEST_ASSERT_EQUAL_STRING("SIGCONT", control_signal_name(CONTROL_RESUME));
  TEST_ASSERT_EQUAL_STRING("SIGTERM", control_signal_name(CONTROL_TERMINATE));
  TEST_ASSERT_EQUAL_STRING("SIGKILL", control_signal_name(CONTROL_KILL));
  TEST_ASSERT_EQUAL_STRING("SIGCONT", control_signal_name((ControlAction)99));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(protects_system_processes_and_itself);
  RUN_TEST(pauses_and_resumes_a_process);
  RUN_TEST(terminates_a_paused_process);
  RUN_TEST(reports_a_missing_process);
  RUN_TEST(sends_a_harmless_signal_for_an_unknown_action);
  RUN_TEST(names_every_signal);
  return UNITY_END();
}
