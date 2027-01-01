#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unity.h>

#include "process.h"

#define SECOND 1000000000ULL

static Process measure(Process before, Process now, unsigned long long elapsed)
{
  ProcessList previous = {&before, 1};
  ProcessList current = {&now, 1};

  process_list_measure_cpu(&current, &previous, elapsed);
  return now;
}

static Process with_usage(pid_t pid, unsigned long long cpu_time_ns)
{
  Process process = {
      .pid = pid,
      .has_usage = true,
      .cpu_time_ns = cpu_time_ns,
      .memory_bytes = 4096,
  };

  return process;
}

static void divides_cpu_time_by_elapsed_time(void)
{
  Process half =
      measure(with_usage(5, SECOND), with_usage(5, SECOND * 3 / 2), SECOND);
  Process two_cores =
      measure(with_usage(5, 0), with_usage(5, SECOND * 2), SECOND);

  TEST_ASSERT_TRUE(half.has_cpu_percent);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 50.0, half.cpu_percent);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 200.0, two_cores.cpu_percent);
}

static void adds_each_measurement_to_the_history(void)
{
  Process before = with_usage(5, 0);

  history_push(&before.history, 12.5, 1024);

  Process now = measure(before, with_usage(5, SECOND / 4), SECOND);

  TEST_ASSERT_EQUAL_INT(2, now.history.count);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 12.5, now.history.cpu_percent[0]);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 25.0, now.history.cpu_percent[1]);
  TEST_ASSERT_EQUAL_UINT64(4096, now.history.memory_bytes[1]);
}

static void skips_processes_without_a_match(void)
{
  Process now = measure(with_usage(5, 0), with_usage(6, SECOND), SECOND);

  TEST_ASSERT_FALSE(now.has_cpu_percent);
  TEST_ASSERT_EQUAL_INT(0, now.history.count);
}

static void skips_processes_without_usage(void)
{
  Process hidden = {.pid = 5};
  Process appeared = measure(hidden, with_usage(5, SECOND), SECOND);
  Process vanished = measure(with_usage(5, 0), hidden, SECOND);

  TEST_ASSERT_FALSE(appeared.has_cpu_percent);
  TEST_ASSERT_FALSE(vanished.has_cpu_percent);
}

static void skips_impossible_measurements(void)
{
  Process reused = measure(with_usage(5, SECOND), with_usage(5, 0), SECOND);
  Process instant = measure(with_usage(5, 0), with_usage(5, SECOND), 0);

  TEST_ASSERT_FALSE(reused.has_cpu_percent);
  TEST_ASSERT_FALSE(instant.has_cpu_percent);
}

static void matches_processes_by_pid_in_any_order(void)
{
  Process before[3] = {with_usage(30, 0), with_usage(10, 0), with_usage(20, 0)};
  Process now[3] = {
      with_usage(10, SECOND / 10),
      with_usage(20, SECOND / 5),
      with_usage(30, SECOND / 2),
  };
  ProcessList previous = {before, 3};
  ProcessList current = {now, 3};

  process_list_measure_cpu(&current, &previous, SECOND);

  TEST_ASSERT_DOUBLE_WITHIN(0.001, 10.0, now[0].cpu_percent);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 20.0, now[1].cpu_percent);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 50.0, now[2].cpu_percent);
}

static void frees_a_list_and_resets_it(void)
{
  ProcessList list = {calloc(2, sizeof(Process)), 2};

  process_list_free(&list);
  TEST_ASSERT_NULL(list.items);
  TEST_ASSERT_EQUAL_INT(0, list.count);
  process_list_free(&list);
}

static void expect_name(const char *expected, const char *name,
                        const char *path)
{
  Process process = {0};

  snprintf(process.name, sizeof(process.name), "%s", name);
  process_complete_name(&process, path);
  TEST_ASSERT_EQUAL_STRING(expected, process.name);
}

static void completes_a_cut_name_from_its_path(void)
{
  expect_name("Chromium Helper (Renderer)", "Chromium Helper (Rend",
              "/Applications/Chromium.app/Chromium Helper (Renderer)");
  expect_name("systemd-journald", "systemd-journal", "systemd-journald");
}

static void keeps_a_name_that_differs_from_its_path(void)
{
  expect_name("my-long-script-", "my-long-script-", "/usr/bin/python3");
  expect_name("my-long-script-", "my-long-script-", "/usr/bin/my-long");
  expect_name("my-long-script-", "my-long-script-", "");
}

static void cuts_a_completed_name_to_its_size(void)
{
  char path[PROCESS_NAME_SIZE + 20];
  Process process = {.name = "aaa"};

  memset(path, 'a', sizeof(path) - 1);
  path[sizeof(path) - 1] = '\0';
  process_complete_name(&process, path);
  TEST_ASSERT_EQUAL_INT(PROCESS_NAME_SIZE - 1, strlen(process.name));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(divides_cpu_time_by_elapsed_time);
  RUN_TEST(adds_each_measurement_to_the_history);
  RUN_TEST(skips_processes_without_a_match);
  RUN_TEST(skips_processes_without_usage);
  RUN_TEST(skips_impossible_measurements);
  RUN_TEST(matches_processes_by_pid_in_any_order);
  RUN_TEST(frees_a_list_and_resets_it);
  RUN_TEST(completes_a_cut_name_from_its_path);
  RUN_TEST(keeps_a_name_that_differs_from_its_path);
  RUN_TEST(cuts_a_completed_name_to_its_size);
  return UNITY_END();
}
