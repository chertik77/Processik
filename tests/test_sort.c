#include "sort.h"
#include "test.h"

#define COUNT 6

static void expect_order(SortKey key, const pid_t *expected)
{
  Process items[COUNT] = {
      {.pid = 40, .name = "delta", .has_usage = true, .memory_bytes = 10},
      {
          .pid = 10,
          .name = "Alpha",
          .has_usage = true,
          .memory_bytes = 30,
          .has_cpu_percent = true,
          .cpu_percent = 5.0,
      },
      {.pid = 60, .name = "alpha"},
      {
          .pid = 30,
          .name = "charlie",
          .has_usage = true,
          .memory_bytes = 30,
          .has_cpu_percent = true,
          .cpu_percent = 90.0,
      },
      {
          .pid = 20,
          .name = "bravo",
          .has_usage = true,
          .memory_bytes = 20,
          .has_cpu_percent = true,
          .cpu_percent = 5.0,
      },
      {.pid = 50, .name = "echo"},
  };
  ProcessList list = {items, COUNT};

  process_list_sort(&list, key);

  for (int i = 0; i < COUNT; i++)
  {
    CHECK_INT(items[i].pid, expected[i]);
  }
}

static void sorts_by_cpu_with_unknown_last(void)
{
  const pid_t expected[COUNT] = {30, 10, 20, 40, 50, 60};

  expect_order(SORT_CPU, expected);
}

static void sorts_by_memory_with_unknown_last(void)
{
  const pid_t expected[COUNT] = {10, 30, 20, 40, 50, 60};

  expect_order(SORT_MEMORY, expected);
}

static void sorts_by_pid(void)
{
  const pid_t expected[COUNT] = {10, 20, 30, 40, 50, 60};

  expect_order(SORT_PID, expected);
}

static void sorts_by_name_ignoring_case(void)
{
  const pid_t expected[COUNT] = {10, 60, 20, 30, 40, 50};

  expect_order(SORT_NAME, expected);
}

static void falls_back_to_cpu_for_an_unknown_key(void)
{
  const pid_t expected[COUNT] = {30, 10, 20, 40, 50, 60};

  expect_order((SortKey)99, expected);
}

static void accepts_equal_pids(void)
{
  Process items[2] = {{.pid = 7, .name = "same"}, {.pid = 7, .name = "same"}};
  ProcessList list = {items, 2};

  process_list_sort(&list, SORT_PID);
  CHECK_INT(items[0].pid, 7);
  CHECK_INT(items[1].pid, 7);
}

static void parses_every_key(void)
{
  SortKey key = SORT_PID;

  CHECK(sort_key_parse("cpu", &key));
  CHECK_INT(key, SORT_CPU);
  CHECK(sort_key_parse("memory", &key));
  CHECK_INT(key, SORT_MEMORY);
  CHECK(sort_key_parse("pid", &key));
  CHECK_INT(key, SORT_PID);
  CHECK(sort_key_parse("name", &key));
  CHECK_INT(key, SORT_NAME);
}

static void rejects_unknown_keys(void)
{
  SortKey key = SORT_NAME;

  CHECK(!sort_key_parse("size", &key));
  CHECK(!sort_key_parse("CPU", &key));
  CHECK(!sort_key_parse("", &key));
  CHECK_INT(key, SORT_NAME);
}

static void labels_every_key(void)
{
  CHECK_TEXT(sort_key_label(SORT_CPU), "CPU");
  CHECK_TEXT(sort_key_label(SORT_MEMORY), "memory");
  CHECK_TEXT(sort_key_label(SORT_PID), "PID");
  CHECK_TEXT(sort_key_label(SORT_NAME), "name");
  CHECK_TEXT(sort_key_label((SortKey)99), "CPU");
}

static void cycles_through_every_key(void)
{
  CHECK_INT(sort_key_next(SORT_CPU), SORT_MEMORY);
  CHECK_INT(sort_key_next(SORT_MEMORY), SORT_PID);
  CHECK_INT(sort_key_next(SORT_PID), SORT_NAME);
  CHECK_INT(sort_key_next(SORT_NAME), SORT_CPU);
  CHECK_INT(sort_key_next((SortKey)99), SORT_CPU);
}

int main(void)
{
  RUN(sorts_by_cpu_with_unknown_last);
  RUN(sorts_by_memory_with_unknown_last);
  RUN(sorts_by_pid);
  RUN(sorts_by_name_ignoring_case);
  RUN(falls_back_to_cpu_for_an_unknown_key);
  RUN(accepts_equal_pids);
  RUN(parses_every_key);
  RUN(rejects_unknown_keys);
  RUN(labels_every_key);
  RUN(cycles_through_every_key);
  return test_finish("sort");
}
