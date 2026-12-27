#include <stdlib.h>

#include "process.h"
#include "test.h"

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

  CHECK(half.has_cpu_percent);
  CHECK_NUMBER(half.cpu_percent, 50.0);
  CHECK_NUMBER(two_cores.cpu_percent, 200.0);
}

static void adds_each_measurement_to_the_history(void)
{
  Process before = with_usage(5, 0);

  history_push(&before.history, 12.5, 1024);

  Process now = measure(before, with_usage(5, SECOND / 4), SECOND);

  CHECK_INT(now.history.count, 2);
  CHECK_NUMBER(now.history.cpu_percent[0], 12.5);
  CHECK_NUMBER(now.history.cpu_percent[1], 25.0);
  CHECK_INT(now.history.memory_bytes[1], 4096);
}

static void skips_processes_without_a_match(void)
{
  Process now = measure(with_usage(5, 0), with_usage(6, SECOND), SECOND);

  CHECK(!now.has_cpu_percent);
  CHECK_INT(now.history.count, 0);
}

static void skips_processes_without_usage(void)
{
  Process hidden = {.pid = 5};
  Process appeared = measure(hidden, with_usage(5, SECOND), SECOND);
  Process vanished = measure(with_usage(5, 0), hidden, SECOND);

  CHECK(!appeared.has_cpu_percent);
  CHECK(!vanished.has_cpu_percent);
}

static void skips_impossible_measurements(void)
{
  Process reused = measure(with_usage(5, SECOND), with_usage(5, 0), SECOND);
  Process instant = measure(with_usage(5, 0), with_usage(5, SECOND), 0);

  CHECK(!reused.has_cpu_percent);
  CHECK(!instant.has_cpu_percent);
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

  CHECK_NUMBER(now[0].cpu_percent, 10.0);
  CHECK_NUMBER(now[1].cpu_percent, 20.0);
  CHECK_NUMBER(now[2].cpu_percent, 50.0);
}

static void frees_a_list_and_resets_it(void)
{
  ProcessList list = {calloc(2, sizeof(Process)), 2};

  process_list_free(&list);
  CHECK(list.items == NULL);
  CHECK_INT(list.count, 0);
  process_list_free(&list);
}

int main(void)
{
  RUN(divides_cpu_time_by_elapsed_time);
  RUN(adds_each_measurement_to_the_history);
  RUN(skips_processes_without_a_match);
  RUN(skips_processes_without_usage);
  RUN(skips_impossible_measurements);
  RUN(matches_processes_by_pid_in_any_order);
  RUN(frees_a_list_and_resets_it);
  return test_finish("process");
}
