#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "command.h"
#include "platform/platform.h"
#include "test.h"

static bool find_process(pid_t pid, Process *found)
{
  ProcessList list = {NULL, 0};
  bool exists = false;

  CHECK_INT(platform_list_processes(&list), 0);

  for (int i = 0; i < list.count; i++)
  {
    if (list.items[i].pid == pid)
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

  CHECK(find_process(getpid(), &self));
  CHECK_TEXT(self.name, "test_platform");
  CHECK(self.has_uid);
  CHECK_INT(self.uid, getuid());
  CHECK(self.has_usage);
  CHECK(self.cpu_time_ns > 0);
  CHECK(self.memory_bytes > 0);
  CHECK(self.thread_count >= 1);
  CHECK_INT(self.state, 'R');
}

static void sees_a_paused_process(void)
{
  Process child = {0};
  int status = 0;
  pid_t pid = fork();

  if (pid == 0)
  {
    while (true)
    {
      pause();
    }
  }

  CHECK_INT(kill(pid, SIGSTOP), 0);
  CHECK_INT(waitpid(pid, &status, WUNTRACED), pid);
  CHECK(find_process(pid, &child));
  CHECK_INT(child.state, 'T');
  CHECK_INT(kill(pid, SIGKILL), 0);
  CHECK_INT(waitpid(pid, &status, 0), pid);
  CHECK(!find_process(pid, &child));
}

static void reads_system_wide_usage(void)
{
  SystemStats stats = {0};

  CHECK_INT(platform_read_system(&stats), 0);
  CHECK(stats.cpu_count >= 1);
  CHECK(stats.cpu_total_ticks > stats.cpu_busy_ticks);
  CHECK(stats.memory_used_bytes > 0);
  CHECK(stats.memory_total_bytes > stats.memory_used_bytes);
}

static void reads_the_command_of_a_process(void)
{
  char command[COMMAND_SIZE] = "";

  CHECK_INT(platform_read_command(getpid(), command, sizeof(command)), 0);
  CHECK_CONTAINS(command, "tests/test_platform");
}

static void reports_a_missing_process(void)
{
  char command[COMMAND_SIZE] = "";

  CHECK_INT(platform_read_command(-1, command, sizeof(command)), -1);
}

int main(void)
{
  CHECK_INT(platform_init(), 0);
  RUN(describes_the_current_process);
  RUN(sees_a_paused_process);
  RUN(reads_system_wide_usage);
  RUN(reads_the_command_of_a_process);
  RUN(reports_a_missing_process);
  return test_finish("platform");
}
