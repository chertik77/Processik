#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "test.h"

#define PAGE      4096
#define TICK_RATE 100

typedef struct FakeFile
{
  const char *path;
  const char *content;
  size_t length;
} FakeFile;

#define TEXT(path, content) {path, content, sizeof(content) - 1}

#define STAT_FIELDS " 1 1 1 0 -1 0 0 0 0 0 "

static const FakeFile complete[] = {
    TEXT("/proc/stat", "cpu  100 5 45 800 50 3 2 0 0 0\ncpu0 1 1 1 1\n"),
    TEXT("/proc/meminfo", "MemTotal:       16000 kB\n"
                          "MemFree:         1000 kB\n"
                          "MemAvailable:    4000 kB\n"),
    TEXT("/proc/1/comm", "systemd\n"),
    TEXT("/proc/1/stat",
         "1 (systemd) S" STAT_FIELDS "150 50 0 0 20 0 3 0 9 0 25 0\n"),
    TEXT("/proc/1/cmdline", "/sbin/init\0splash\0"),
    TEXT("/proc/2/comm", "kthreadd\n"),
    TEXT("/proc/2/cmdline", ""),
    TEXT("/proc/42/comm", "odd) R (name"),
    TEXT("/proc/42/stat",
         "42 (odd) R (name) T" STAT_FIELDS "1 1 0 0 20 0 1 0 9 0 2 0"),
    TEXT("/proc/43/comm", "broken\n"),
    TEXT("/proc/43/stat", "no closing bracket\n"),
    TEXT("/proc/44/comm", "short\n"),
    TEXT("/proc/44/stat", "44 (short) Z 1 1\n"),
    TEXT("/proc/45/comm", ""),
};

static const FakeFile *files = complete;
static int file_count = sizeof(complete) / sizeof(complete[0]);

static const char *const entries[] = {
    ".", "..", "1", "2", "self", "12ab", "0", "42", "43", "44", "45", "46",
};

static int entry_count = sizeof(entries) / sizeof(entries[0]);
static int next_entry;
static int extra_entries;
static int open_directories;
static bool directory_missing;
static bool calloc_fails;
static bool realloc_fails;
static long clock_ticks = TICK_RATE;
static long page_bytes = PAGE;

static FILE *open_content(const char *content, size_t length)
{
  FILE *file = tmpfile();

  if (file != NULL)
  {
    fwrite(content, 1, length, file);
    fseek(file, 0, SEEK_SET);
  }

  return file;
}

static FILE *fake_fopen(const char *path)
{
  for (int i = 0; i < file_count; i++)
  {
    if (strcmp(files[i].path, path) == 0)
    {
      return open_content(files[i].content, files[i].length);
    }
  }

  if (strncmp(path, "/proc/9", 7) == 0 && strstr(path, "/comm") != NULL)
  {
    return open_content("worker\n", 7);
  }

  return NULL;
}

static DIR *fake_opendir(void)
{
  static char handle;

  if (directory_missing)
  {
    return NULL;
  }

  next_entry = 0;
  open_directories++;
  return (DIR *)&handle;
}

static struct dirent *fake_readdir(void)
{
  static struct dirent entry;

  if (next_entry >= entry_count + extra_entries)
  {
    return NULL;
  }

  if (next_entry < entry_count)
  {
    snprintf(entry.d_name, sizeof(entry.d_name), "%s", entries[next_entry]);
  }
  else
  {
    snprintf(entry.d_name, sizeof(entry.d_name), "%d", 9000 + next_entry);
  }

  next_entry++;
  return &entry;
}

static int fake_stat(const char *path, struct stat *info)
{
  if (strcmp(path, "/proc/1") != 0)
  {
    return -1;
  }

  memset(info, 0, sizeof(*info));
  info->st_uid = 501;
  return 0;
}

static long fake_sysconf(int name)
{
  if (name == _SC_CLK_TCK)
  {
    return clock_ticks;
  }

  return name == _SC_PAGESIZE ? page_bytes : 8;
}

#define fopen(path, mode)     fake_fopen(path)
#define opendir(path)         fake_opendir()
#define readdir(directory)    fake_readdir()
#define closedir(directory)   (open_directories--)
#define stat(path, info)      fake_stat(path, info)
#define sysconf(name)         fake_sysconf(name)
#define calloc(count, size)   (calloc_fails ? NULL : calloc(count, size))
#define realloc(memory, size) (realloc_fails ? NULL : realloc(memory, size))

#include "../src/platform/linux.c"

#undef calloc
#undef realloc

static void use_files(const FakeFile *replacement, int count)
{
  files = replacement;
  file_count = count;
}

static void reset(void)
{
  use_files(complete, sizeof(complete) / sizeof(complete[0]));
  extra_entries = 0;
  directory_missing = false;
  calloc_fails = false;
  realloc_fails = false;
  clock_ticks = TICK_RATE;
  page_bytes = PAGE;
  CHECK_INT(platform_init(), 0);
}

static void needs_clock_and_page_sizes(void)
{
  reset();
  clock_ticks = -1;
  CHECK_INT(platform_init(), -1);
  clock_ticks = TICK_RATE;
  page_bytes = -1;
  CHECK_INT(platform_init(), -1);
}

static void lists_only_numeric_entries_with_a_name(void)
{
  ProcessList list = {NULL, 0};

  reset();
  CHECK_INT(platform_list_processes(&list), 0);
  CHECK_INT(open_directories, 0);
  CHECK_INT(list.count, 5);
  CHECK_INT(list.items[0].pid, 1);
  CHECK_INT(list.items[1].pid, 2);
  CHECK_INT(list.items[2].pid, 42);
  CHECK_INT(list.items[3].pid, 43);
  CHECK_INT(list.items[4].pid, 44);
  process_list_free(&list);
}

static void reads_usage_from_the_stat_file(void)
{
  ProcessList list = {NULL, 0};

  reset();
  CHECK_INT(platform_list_processes(&list), 0);

  const Process *systemd = &list.items[0];

  CHECK_TEXT(systemd->name, "systemd");
  CHECK_INT(systemd->state, 'S');
  CHECK(systemd->has_uid);
  CHECK_INT(systemd->uid, 501);
  CHECK_INT(systemd->thread_count, 3);
  CHECK(systemd->has_usage);
  CHECK_INT(systemd->cpu_time_ns, 2000000000LL);
  CHECK_INT(systemd->memory_bytes, 25LL * PAGE);
  process_list_free(&list);
}

static void survives_brackets_and_spaces_in_names(void)
{
  ProcessList list = {NULL, 0};

  reset();
  CHECK_INT(platform_list_processes(&list), 0);

  const Process *odd = &list.items[2];

  CHECK_TEXT(odd->name, "odd) R (name");
  CHECK_INT(odd->state, 'T');
  CHECK_INT(odd->memory_bytes, 2LL * PAGE);
  process_list_free(&list);
}

static void keeps_processes_without_usage(void)
{
  ProcessList list = {NULL, 0};

  reset();
  CHECK_INT(platform_list_processes(&list), 0);

  for (int i = 1; i < list.count; i++)
  {
    if (list.items[i].pid != 42)
    {
      CHECK(!list.items[i].has_usage);
      CHECK(!list.items[i].has_uid);
    }
  }

  CHECK_INT(list.items[1].state, '?');
  CHECK_INT(list.items[3].state, '?');
  CHECK_INT(list.items[4].state, 'Z');
  process_list_free(&list);
}

static void grows_for_many_processes(void)
{
  ProcessList list = {NULL, 0};

  reset();
  extra_entries = 600;
  CHECK_INT(platform_list_processes(&list), 0);
  CHECK_INT(list.count, 605);
  CHECK_TEXT(list.items[604].name, "worker");
  process_list_free(&list);
}

static void reports_listing_failures(void)
{
  ProcessList list = {NULL, 0};

  reset();
  directory_missing = true;
  CHECK_INT(platform_list_processes(&list), -1);
  directory_missing = false;
  calloc_fails = true;
  CHECK_INT(platform_list_processes(&list), -1);
  calloc_fails = false;
  realloc_fails = true;
  extra_entries = 600;
  CHECK_INT(platform_list_processes(&list), -1);
  CHECK_INT(open_directories, 0);
  process_list_free(&list);
}

static void reads_system_wide_usage(void)
{
  SystemStats stats = {0};

  reset();
  CHECK_INT(platform_read_system(&stats), 0);
  CHECK_INT(stats.cpu_busy_ticks, 155);
  CHECK_INT(stats.cpu_total_ticks, 1005);
  CHECK_INT(stats.memory_total_bytes, 16000LL * 1024);
  CHECK_INT(stats.memory_used_bytes, 12000LL * 1024);
  CHECK_INT(stats.cpu_count, 8);
}

static void expect_bad_system(const FakeFile *replacement, int count)
{
  SystemStats stats = {0};

  use_files(replacement, count);
  CHECK_INT(platform_read_system(&stats), -1);
}

static void rejects_unexpected_system_files(void)
{
  const FakeFile good_cpu = TEXT("/proc/stat", "cpu 1 1 1 1 1 1 1 1\n");
  const FakeFile empty[] = {TEXT("/proc/stat", "\n")};
  const FakeFile label[] = {TEXT("/proc/stat", "intr 1 2 3 4 5\n")};
  const FakeFile short_cpu[] = {TEXT("/proc/stat", "cpu 1 2 3\n")};
  const FakeFile no_memory[] = {good_cpu};
  const FakeFile no_total[] = {
      good_cpu,
      TEXT("/proc/meminfo", "MemAvailable: 5 kB\n"),
  };
  const FakeFile too_much[] = {
      good_cpu,
      TEXT("/proc/meminfo", "MemTotal: 4 kB\nMemAvailable: 5 kB\n"),
  };

  reset();
  expect_bad_system(NULL, 0);
  expect_bad_system(empty, 1);
  expect_bad_system(label, 1);
  expect_bad_system(short_cpu, 1);
  expect_bad_system(no_memory, 1);
  expect_bad_system(no_total, 2);
  expect_bad_system(too_much, 2);
}

static void reads_the_command_of_a_process(void)
{
  char command[COMMAND_SIZE] = "";

  reset();
  CHECK_INT(platform_read_command(1, command, sizeof(command)), 0);
  CHECK_TEXT(command, "/sbin/init splash");
  CHECK_INT(platform_read_command(2, command, sizeof(command)), -1);
  CHECK_INT(platform_read_command(46, command, sizeof(command)), -1);
}

int main(void)
{
  RUN(needs_clock_and_page_sizes);
  RUN(lists_only_numeric_entries_with_a_name);
  RUN(reads_usage_from_the_stat_file);
  RUN(survives_brackets_and_spaces_in_names);
  RUN(keeps_processes_without_usage);
  RUN(grows_for_many_processes);
  RUN(reports_listing_failures);
  RUN(reads_system_wide_usage);
  RUN(rejects_unexpected_system_files);
  RUN(reads_the_command_of_a_process);
  return test_finish("linux");
}
