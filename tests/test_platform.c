#include <signal.h>
#include <stdbool.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <unity.h>

#include "command.h"
#include "platform/platform.h"
#include "support/assertions.h"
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

static bool find_process(pid_t wanted, Process *found)
{
  ProcessList list = {NULL, 0};
  bool exists = false;

  TEST_ASSERT_EQUAL_INT(0, platform_list_processes(&list));

  for (int i = 0; i < list.count; i++)
  {
    if (list.items[i].pid == wanted)
    {
      *found = list.items[i];
      exists = true;
    }
  }

  process_list_free(&list);
  return exists;
}

static void use_some_cpu(void)
{
  while (clock() < CLOCKS_PER_SEC / 20)
  {
  }
}

static void describes_the_current_process(void)
{
  Process self = {0};

  use_some_cpu();

  TEST_ASSERT_TRUE(find_process(getpid(), &self));
  TEST_ASSERT_EQUAL_STRING("test_platform", self.name);
  TEST_ASSERT_TRUE(self.has_uid);
  TEST_ASSERT_EQUAL_INT(getuid(), self.uid);
  TEST_ASSERT_TRUE(self.has_usage);
  TEST_ASSERT_GREATER_THAN_UINT64(0, self.cpu_time_ns);
  TEST_ASSERT_GREATER_THAN_UINT64(0, self.memory_bytes);
  TEST_ASSERT_GREATER_OR_EQUAL(1, self.thread_count);
  TEST_ASSERT_EQUAL_CHAR('R', self.state);
}

static void sees_a_paused_process(void)
{
  Process paused = {0};
  int status = 0;

  TEST_ASSERT_EQUAL_INT(0, kill(pid, SIGSTOP));
  TEST_ASSERT_EQUAL_INT(pid, waitpid(pid, &status, WUNTRACED));
  TEST_ASSERT_TRUE(find_process(pid, &paused));
  TEST_ASSERT_EQUAL_CHAR('T', paused.state);
  TEST_ASSERT_EQUAL_INT(0, kill(pid, SIGKILL));
  TEST_ASSERT_EQUAL_INT(pid, waitpid(pid, &status, 0));
  TEST_ASSERT_FALSE(find_process(pid, &paused));
}

static void reads_system_wide_usage(void)
{
  SystemStats stats = {0};

  TEST_ASSERT_EQUAL_INT(0, platform_read_system(&stats));
  TEST_ASSERT_GREATER_OR_EQUAL(1, stats.cpu_count);
  TEST_ASSERT_GREATER_THAN_UINT64(stats.cpu_busy_ticks, stats.cpu_total_ticks);
  TEST_ASSERT_GREATER_THAN_UINT64(0, stats.memory_used_bytes);
  TEST_ASSERT_GREATER_THAN_UINT64(stats.memory_used_bytes,
                                  stats.memory_total_bytes);
}

static void reads_the_command_of_a_process(void)
{
  char command[COMMAND_SIZE] = "";

  TEST_ASSERT_EQUAL_INT(
      0, platform_read_command(getpid(), command, sizeof(command)));
  ASSERT_CONTAINS("tests/test_platform", command);
}

static void reports_a_missing_process(void)
{
  char command[COMMAND_SIZE] = "";

  TEST_ASSERT_EQUAL_INT(-1,
                        platform_read_command(-1, command, sizeof(command)));
}

static void sees_a_zombie(void)
{
  Process zombie = {0};
  siginfo_t info;

  TEST_ASSERT_EQUAL_INT(0, kill(pid, SIGKILL));
  TEST_ASSERT_EQUAL_INT(0, waitid(P_PID, pid, &info, WEXITED | WNOWAIT));
  TEST_ASSERT_TRUE(find_process(pid, &zombie));
  TEST_ASSERT_EQUAL_CHAR('Z', zombie.state);
}

int main(void)
{
  UNITY_BEGIN();
  TEST_ASSERT_EQUAL_INT(0, platform_init());
  RUN_TEST(describes_the_current_process);
  RUN_TEST(sees_a_paused_process);
  RUN_TEST(reads_system_wide_usage);
  RUN_TEST(reads_the_command_of_a_process);
  RUN_TEST(reports_a_missing_process);
  RUN_TEST(sees_a_zombie);
  return UNITY_END();
}
