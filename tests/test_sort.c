#include <stdbool.h>
#include <unity.h>

#include "sort.h"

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
    TEST_ASSERT_EQUAL_INT(expected[i], items[i].pid);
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
  TEST_ASSERT_EQUAL_INT(7, items[0].pid);
  TEST_ASSERT_EQUAL_INT(7, items[1].pid);
}

static void parses_every_key(void)
{
  SortKey key = SORT_PID;

  TEST_ASSERT_TRUE(sort_key_parse("cpu", &key));
  TEST_ASSERT_EQUAL_INT(SORT_CPU, key);
  TEST_ASSERT_TRUE(sort_key_parse("memory", &key));
  TEST_ASSERT_EQUAL_INT(SORT_MEMORY, key);
  TEST_ASSERT_TRUE(sort_key_parse("pid", &key));
  TEST_ASSERT_EQUAL_INT(SORT_PID, key);
  TEST_ASSERT_TRUE(sort_key_parse("name", &key));
  TEST_ASSERT_EQUAL_INT(SORT_NAME, key);
}

static void rejects_unknown_keys(void)
{
  SortKey key = SORT_NAME;

  TEST_ASSERT_FALSE(sort_key_parse("size", &key));
  TEST_ASSERT_FALSE(sort_key_parse("CPU", &key));
  TEST_ASSERT_FALSE(sort_key_parse("", &key));
  TEST_ASSERT_EQUAL_INT(SORT_NAME, key);
}

static void labels_every_key(void)
{
  TEST_ASSERT_EQUAL_STRING("CPU", sort_key_label(SORT_CPU));
  TEST_ASSERT_EQUAL_STRING("memory", sort_key_label(SORT_MEMORY));
  TEST_ASSERT_EQUAL_STRING("PID", sort_key_label(SORT_PID));
  TEST_ASSERT_EQUAL_STRING("name", sort_key_label(SORT_NAME));
  TEST_ASSERT_EQUAL_STRING("CPU", sort_key_label((SortKey)99));
}

static void cycles_through_every_key(void)
{
  TEST_ASSERT_EQUAL_INT(SORT_MEMORY, sort_key_next(SORT_CPU));
  TEST_ASSERT_EQUAL_INT(SORT_PID, sort_key_next(SORT_MEMORY));
  TEST_ASSERT_EQUAL_INT(SORT_NAME, sort_key_next(SORT_PID));
  TEST_ASSERT_EQUAL_INT(SORT_CPU, sort_key_next(SORT_NAME));
  TEST_ASSERT_EQUAL_INT(SORT_CPU, sort_key_next((SortKey)99));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(sorts_by_cpu_with_unknown_last);
  RUN_TEST(sorts_by_memory_with_unknown_last);
  RUN_TEST(sorts_by_pid);
  RUN_TEST(sorts_by_name_ignoring_case);
  RUN_TEST(falls_back_to_cpu_for_an_unknown_key);
  RUN_TEST(accepts_equal_pids);
  RUN_TEST(parses_every_key);
  RUN_TEST(rejects_unknown_keys);
  RUN_TEST(labels_every_key);
  RUN_TEST(cycles_through_every_key);
  return UNITY_END();
}
