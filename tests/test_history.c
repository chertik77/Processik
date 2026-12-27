#include "history.h"
#include "test.h"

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

  CHECK_INT(history.count, 3);
  CHECK_INT(history.start, 0);

  for (int i = 0; i < 3; i++)
  {
    int slot = history_slot(&history, i);

    CHECK_NUMBER(history.cpu_percent[slot], i);
    CHECK_INT(history.memory_bytes[slot], i * 1024LL);
  }
}

static void overwrites_the_oldest_when_full(void)
{
  History history = {0};

  push_numbers(&history, HISTORY_SIZE + 5);

  int oldest = history_slot(&history, 0);
  int newest = history_slot(&history, HISTORY_SIZE - 1);

  CHECK_INT(history.count, HISTORY_SIZE);
  CHECK_NUMBER(history.cpu_percent[oldest], 5);
  CHECK_NUMBER(history.cpu_percent[newest], HISTORY_SIZE + 4);
  CHECK_INT(history.memory_bytes[newest], (HISTORY_SIZE + 4) * 1024LL);
}

static void wraps_around_to_the_first_slot(void)
{
  History history = {0};

  push_numbers(&history, HISTORY_SIZE * 2);

  CHECK_INT(history.start, 0);
  CHECK_NUMBER(history.cpu_percent[0], HISTORY_SIZE);
}

int main(void)
{
  RUN(keeps_samples_in_order);
  RUN(overwrites_the_oldest_when_full);
  RUN(wraps_around_to_the_first_slot);
  return test_finish("history");
}
