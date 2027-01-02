#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/proc.h>
#include <sys/sysctl.h>
#include <unistd.h>
#include <unity.h>

#include "support/assertions.h"

typedef enum Failure
{
  FAIL_NOTHING,
  FAIL_TIMEBASE,
  FAIL_MEMORY_SIZE,
  FAIL_PAGE_SIZE,
  FAIL_PID_COUNT,
  FAIL_PID_LIST,
  FAIL_PID_MEMORY,
  FAIL_LIST_MEMORY,
  FAIL_CPU_LOAD,
  FAIL_VM_INFO,
  FAIL_COMMAND_MEMORY,
  FAIL_COMMAND_READ,
} Failure;

static Failure failure;

typedef struct FakeProcess
{
  bool full_info;
  bool short_info;
  bool task_info;
  const char *name;
  const char *comm;
  const char *path;
  unsigned int status;
  int running_threads;
} FakeProcess;

static const FakeProcess *fake;

static int fake_proc_pidinfo(int pid, int flavor, int argument, void *out,
                             int size)
{
  if (fake == NULL)
  {
    return proc_pidinfo(pid, flavor, argument, out, size);
  }

  memset(out, 0, size);

  if (fake->status == SZOMB && argument == 0)
  {
    return 0;
  }

  if (flavor == PROC_PIDTBSDINFO && fake->full_info)
  {
    struct proc_bsdinfo *info = out;

    snprintf(info->pbi_name, sizeof(info->pbi_name), "%s", fake->name);
    snprintf(info->pbi_comm, sizeof(info->pbi_comm), "%s", fake->comm);
    info->pbi_status = fake->status;
    info->pbi_uid = 501;
    return size;
  }

  if (flavor == PROC_PIDT_SHORTBSDINFO && fake->short_info)
  {
    struct proc_bsdshortinfo *info = out;

    snprintf(info->pbsi_comm, sizeof(info->pbsi_comm), "%s", fake->comm);
    info->pbsi_status = fake->status;
    info->pbsi_uid = 0;
    return size;
  }

  if (flavor == PROC_PIDTASKINFO && fake->task_info)
  {
    struct proc_taskinfo *info = out;

    info->pti_resident_size = 8192;
    info->pti_threadnum = 4;
    info->pti_numrunning = fake->running_threads;
    return size;
  }

  return 0;
}

static int fake_proc_pidpath(int pid, char *out, int size)
{
  if (fake == NULL)
  {
    return proc_pidpath(pid, out, size);
  }

  if (fake->path == NULL)
  {
    return 0;
  }

  return snprintf(out, size, "%s", fake->path);
}

static int fake_proc_listpids(void *pids, int size)
{
  if (failure == (pids == NULL ? FAIL_PID_COUNT : FAIL_PID_LIST))
  {
    return 0;
  }

  if (fake != NULL && pids != NULL)
  {
    *(pid_t *)pids = 77;
    return sizeof(pid_t);
  }

  return proc_listpids(PROC_ALL_PIDS, 0, pids, size);
}

static void *fake_calloc(size_t count, size_t size)
{
  if (failure == (size == sizeof(pid_t) ? FAIL_PID_MEMORY : FAIL_LIST_MEMORY))
  {
    return NULL;
  }

  return calloc(count, size);
}

static int fake_sysctl(int *mib, void *out, size_t *size)
{
  if (failure == FAIL_COMMAND_READ && out != NULL)
  {
    return -1;
  }

  return sysctl(mib, 3, out, size, NULL, 0);
}

#define mach_timebase_info(info)                                               \
  (failure == FAIL_TIMEBASE ? KERN_FAILURE : mach_timebase_info(info))
#define sysctlbyname(name, out, size, new_value, new_size)                     \
  (failure == FAIL_MEMORY_SIZE                                                 \
       ? -1                                                                    \
       : sysctlbyname(name, out, size, new_value, new_size))
#define host_page_size(port, size)                                             \
  (failure == FAIL_PAGE_SIZE ? KERN_FAILURE : host_page_size(port, size))
#define host_statistics(port, flavor, info, count)                             \
  (failure == FAIL_CPU_LOAD ? KERN_FAILURE                                     \
                            : host_statistics(port, flavor, info, count))
#define host_statistics64(port, flavor, info, count)                           \
  (failure == FAIL_VM_INFO ? KERN_FAILURE                                      \
                           : host_statistics64(port, flavor, info, count))
#define malloc(size) (failure == FAIL_COMMAND_MEMORY ? NULL : malloc(size))
#define calloc(count, size) fake_calloc(count, size)
#define sysctl(mib, length, out, size, new_value, new_size)                    \
  fake_sysctl(mib, out, size)
#define proc_pidinfo(pid, flavor, argument, out, size)                         \
  fake_proc_pidinfo(pid, flavor, argument, out, size)
#define proc_pidpath(pid, out, size) fake_proc_pidpath(pid, out, size)
#define proc_listpids(type, argument, pids, size) fake_proc_listpids(pids, size)

#include "../src/platform/darwin.c"

static void needs_every_system_constant(void)
{
  const Failure failures[] = {FAIL_TIMEBASE, FAIL_MEMORY_SIZE, FAIL_PAGE_SIZE};

  for (int i = 0; i < 3; i++)
  {
    failure = failures[i];
    TEST_ASSERT_EQUAL_INT(-1, platform_init());
  }

  failure = FAIL_NOTHING;
  TEST_ASSERT_EQUAL_INT(0, platform_init());
}

static void reads_from_the_kernel(void)
{
  ProcessList list = {NULL, 0};
  SystemStats stats = {0};
  char command[COMMAND_SIZE] = "";

  TEST_ASSERT_EQUAL_INT(0, platform_init());
  TEST_ASSERT_EQUAL_INT(0, platform_list_processes(&list));
  TEST_ASSERT_GREATER_THAN(1, list.count);
  TEST_ASSERT_EQUAL_INT(0, platform_read_system(&stats));
  TEST_ASSERT_GREATER_THAN_UINT64(stats.memory_used_bytes,
                                  stats.memory_total_bytes);
  TEST_ASSERT_EQUAL_INT(
      0, platform_read_command(getpid(), command, sizeof(command)));
  ASSERT_CONTAINS("tests/test_darwin", command);
  TEST_ASSERT_EQUAL_INT(-1,
                        platform_read_command(-1, command, sizeof(command)));
  process_list_free(&list);
}

static void reports_listing_failures(void)
{
  const Failure failures[] = {
      FAIL_PID_COUNT,
      FAIL_PID_MEMORY,
      FAIL_PID_LIST,
      FAIL_LIST_MEMORY,
  };

  for (int i = 0; i < 4; i++)
  {
    ProcessList list = {NULL, 0};

    failure = failures[i];
    TEST_ASSERT_EQUAL_INT(-1, platform_list_processes(&list));
    TEST_ASSERT_NULL(list.items);
  }

  failure = FAIL_NOTHING;
}

static void reports_system_failures(void)
{
  SystemStats stats;

  failure = FAIL_CPU_LOAD;
  TEST_ASSERT_EQUAL_INT(-1, platform_read_system(&stats));
  failure = FAIL_VM_INFO;
  TEST_ASSERT_EQUAL_INT(-1, platform_read_system(&stats));
  failure = FAIL_NOTHING;
}

static void reports_command_failures(void)
{
  char command[COMMAND_SIZE];

  failure = FAIL_COMMAND_MEMORY;
  TEST_ASSERT_EQUAL_INT(
      -1, platform_read_command(getpid(), command, sizeof(command)));
  failure = FAIL_COMMAND_READ;
  TEST_ASSERT_EQUAL_INT(
      -1, platform_read_command(getpid(), command, sizeof(command)));
  failure = FAIL_NOTHING;
}

static Process list_fake(const FakeProcess *process)
{
  ProcessList list = {NULL, 0};
  Process result = {0};

  fake = process;
  TEST_ASSERT_EQUAL_INT(0, platform_list_processes(&list));
  fake = NULL;

  if (list.count == 1)
  {
    result = list.items[0];
  }

  process_list_free(&list);
  return result;
}

static void prefers_the_long_name(void)
{
  const FakeProcess named = {
      .full_info = true,
      .name = "a long process name",
      .comm = "a long process n",
  };
  const FakeProcess unnamed = {.full_info = true, .name = "", .comm = "short"};
  Process process = list_fake(&named);

  TEST_ASSERT_EQUAL_INT(77, process.pid);
  TEST_ASSERT_EQUAL_STRING("a long process name", process.name);
  TEST_ASSERT_EQUAL_INT(501, process.uid);
  TEST_ASSERT_EQUAL_STRING("short", list_fake(&unnamed).name);
}

static void completes_names_the_kernel_cut(void)
{
  FakeProcess process = {
      .full_info = true,
      .name = "Chromium Helper (Aperitif Rende",
      .comm = "Chromium Helper",
      .path = "/Applications/Chromium Helper (Aperitif Renderer)",
  };

  TEST_ASSERT_EQUAL_STRING("Chromium Helper (Aperitif Renderer)",
                           list_fake(&process).name);
  process.path = NULL;
  TEST_ASSERT_EQUAL_STRING("Chromium Helper (Aperitif Rende",
                           list_fake(&process).name);
  process.name = "";
  process.comm = "findmybeaconing";
  process.path = "/usr/libexec/findmybeaconingd";
  TEST_ASSERT_EQUAL_STRING("findmybeaconingd", list_fake(&process).name);
  process.full_info = false;
  process.short_info = true;
  TEST_ASSERT_EQUAL_STRING("findmybeaconingd", list_fake(&process).name);
  process.comm = "findmy";
  TEST_ASSERT_EQUAL_STRING("findmy", list_fake(&process).name);
}

static void falls_back_to_short_info(void)
{
  const FakeProcess restricted = {.short_info = true, .comm = "root daemon"};
  Process process = list_fake(&restricted);

  TEST_ASSERT_EQUAL_STRING("root daemon", process.name);
  TEST_ASSERT_TRUE(process.has_uid);
  TEST_ASSERT_EQUAL_INT(0, process.uid);
  TEST_ASSERT_FALSE(process.has_usage);
  TEST_ASSERT_EQUAL_CHAR('?', process.state);
}

static void skips_processes_that_already_exited(void)
{
  const FakeProcess gone = {.full_info = false};

  TEST_ASSERT_EQUAL_INT(0, list_fake(&gone).pid);
}

static void maps_every_state(void)
{
  FakeProcess process = {
      .full_info = true,
      .task_info = true,
      .name = "state",
      .comm = "state",
      .running_threads = 1,
  };

  TEST_ASSERT_EQUAL_CHAR('R', list_fake(&process).state);
  TEST_ASSERT_EQUAL_INT(4, list_fake(&process).thread_count);
  TEST_ASSERT_EQUAL_UINT64(8192, list_fake(&process).memory_bytes);
  process.running_threads = 0;
  TEST_ASSERT_EQUAL_CHAR('S', list_fake(&process).state);
  process.status = SSTOP;
  TEST_ASSERT_EQUAL_CHAR('T', list_fake(&process).state);
  process.status = SZOMB;
  TEST_ASSERT_EQUAL_CHAR('Z', list_fake(&process).state);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(needs_every_system_constant);
  RUN_TEST(reads_from_the_kernel);
  RUN_TEST(reports_listing_failures);
  RUN_TEST(reports_system_failures);
  RUN_TEST(reports_command_failures);
  RUN_TEST(prefers_the_long_name);
  RUN_TEST(completes_names_the_kernel_cut);
  RUN_TEST(falls_back_to_short_info);
  RUN_TEST(skips_processes_that_already_exited);
  RUN_TEST(maps_every_state);
  return UNITY_END();
}
