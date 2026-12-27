#include <unity.h>

#include "history.h"

static void push_numbers(History *history, int count)
{
  for (int i = 0; i < count; i++)
  {
    history_push(history, i, (unsigned long long)i * 1024LL);
  }
}

static void keeps_samples_in_order(void)
{
  History history = {0};

  push_numbers(&history, 3);

  TEST_ASSERT_EQUAL_INT(3, history.count);
  TEST_ASSERT_EQUAL_INT(0, history.start);

  for (int i = 0; i < 3; i++)
  {
    int slot = history_slot(&history, i);

    TEST_ASSERT_DOUBLE_WITHIN(0.001, i, history.cpu_percent[slot]);
    TEST_ASSERT_EQUAL_UINT64(i * 1024LL, history.memory_bytes[slot]);
  }
}

static void overwrites_the_oldest_when_full(void)
{
  History history = {0};

  push_numbers(&history, HISTORY_SIZE + 5);

  int oldest = history_slot(&history, 0);
  int newest = history_slot(&history, HISTORY_SIZE - 1);

  TEST_ASSERT_EQUAL_INT(HISTORY_SIZE, history.count);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 5, history.cpu_percent[oldest]);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, HISTORY_SIZE + 4,
                            history.cpu_percent[newest]);
  TEST_ASSERT_EQUAL_UINT64((HISTORY_SIZE + 4) * 1024LL,
                           history.memory_bytes[newest]);
}

static void wraps_around_to_the_first_slot(void)
{
  History history = {0};

  push_numbers(&history, HISTORY_SIZE * 2);

  TEST_ASSERT_EQUAL_INT(0, history.start);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, HISTORY_SIZE, history.cpu_percent[0]);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(keeps_samples_in_order);
  RUN_TEST(overwrites_the_oldest_when_full);
  RUN_TEST(wraps_around_to_the_first_slot);
  return UNITY_END();
}
