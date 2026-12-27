#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/proc.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include "test.h"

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
  unsigned int status;
  int running_threads;
} FakeProcess;

static const FakeProcess *fake;

static int fake_proc_pidinfo(int pid, int flavor, void *out, int size)
{
  if (fake == NULL)
  {
    return proc_pidinfo(pid, flavor, 0, out, size);
  }

  memset(out, 0, size);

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
  fake_proc_pidinfo(pid, flavor, out, size)
#define proc_listpids(type, argument, pids, size) fake_proc_listpids(pids, size)

#include "../src/platform/darwin.c"

static void needs_every_system_constant(void)
{
  const Failure failures[] = {FAIL_TIMEBASE, FAIL_MEMORY_SIZE, FAIL_PAGE_SIZE};

  for (int i = 0; i < 3; i++)
  {
    failure = failures[i];
    CHECK_INT(platform_init(), -1);
  }

  failure = FAIL_NOTHING;
  CHECK_INT(platform_init(), 0);
}

static void reads_from_the_kernel(void)
{
  ProcessList list = {NULL, 0};
  SystemStats stats = {0};
  char command[COMMAND_SIZE] = "";

  CHECK_INT(platform_init(), 0);
  CHECK_INT(platform_list_processes(&list), 0);
  CHECK(list.count > 1);
  CHECK_INT(platform_read_system(&stats), 0);
  CHECK(stats.memory_total_bytes > stats.memory_used_bytes);
  CHECK_INT(platform_read_command(getpid(), command, sizeof(command)), 0);
  CHECK_CONTAINS(command, "tests/test_darwin");
  CHECK_INT(platform_read_command(-1, command, sizeof(command)), -1);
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
    CHECK_INT(platform_list_processes(&list), -1);
    CHECK(list.items == NULL);
  }

  failure = FAIL_NOTHING;
}

static void reports_system_failures(void)
{
  SystemStats stats;

  failure = FAIL_CPU_LOAD;
  CHECK_INT(platform_read_system(&stats), -1);
  failure = FAIL_VM_INFO;
  CHECK_INT(platform_read_system(&stats), -1);
  failure = FAIL_NOTHING;
}

static void reports_command_failures(void)
{
  char command[COMMAND_SIZE];

  failure = FAIL_COMMAND_MEMORY;
  CHECK_INT(platform_read_command(getpid(), command, sizeof(command)), -1);
  failure = FAIL_COMMAND_READ;
  CHECK_INT(platform_read_command(getpid(), command, sizeof(command)), -1);
  failure = FAIL_NOTHING;
}

static Process list_fake(const FakeProcess *process)
{
  ProcessList list = {NULL, 0};
  Process result = {0};

  fake = process;
  CHECK_INT(platform_list_processes(&list), 0);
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

  CHECK_INT(process.pid, 77);
  CHECK_TEXT(process.name, "a long process name");
  CHECK_INT(process.uid, 501);
  CHECK_TEXT(list_fake(&unnamed).name, "short");
}

static void falls_back_to_short_info(void)
{
  const FakeProcess restricted = {.short_info = true, .comm = "root daemon"};
  Process process = list_fake(&restricted);

  CHECK_TEXT(process.name, "root daemon");
  CHECK(process.has_uid);
  CHECK_INT(process.uid, 0);
  CHECK(!process.has_usage);
  CHECK_INT(process.state, '?');
}

static void skips_processes_that_already_exited(void)
{
  const FakeProcess gone = {.full_info = false};

  CHECK_INT(list_fake(&gone).pid, 0);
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

  CHECK_INT(list_fake(&process).state, 'R');
  CHECK_INT(list_fake(&process).thread_count, 4);
  CHECK_INT(list_fake(&process).memory_bytes, 8192);
  process.running_threads = 0;
  CHECK_INT(list_fake(&process).state, 'S');
  process.status = SSTOP;
  CHECK_INT(list_fake(&process).state, 'T');
  process.status = SZOMB;
  CHECK_INT(list_fake(&process).state, 'Z');
}

int main(void)
{
  RUN(needs_every_system_constant);
  RUN(reads_from_the_kernel);
  RUN(reports_listing_failures);
  RUN(reports_system_failures);
  RUN(reports_command_failures);
  RUN(prefers_the_long_name);
  RUN(falls_back_to_short_info);
  RUN(skips_processes_that_already_exited);
  RUN(maps_every_state);
  return test_finish("darwin");
}
