#include <string.h>
#include <unity.h>

#include "search.h"

static const Process safari = {.pid = 1490, .name = "Safari"};

static void matches_everything_when_empty(void)
{
  TEST_ASSERT_TRUE(search_matches(&safari, ""));
}

static void matches_any_part_of_the_name(void)
{
  TEST_ASSERT_TRUE(search_matches(&safari, "Safari"));
  TEST_ASSERT_TRUE(search_matches(&safari, "Saf"));
  TEST_ASSERT_TRUE(search_matches(&safari, "far"));
  TEST_ASSERT_TRUE(search_matches(&safari, "ari"));
}

static void ignores_case(void)
{
  TEST_ASSERT_TRUE(search_matches(&safari, "SAFARI"));
  TEST_ASSERT_TRUE(search_matches(&safari, "safari"));
}

static void rejects_other_names(void)
{
  TEST_ASSERT_FALSE(search_matches(&safari, "finder"));
  TEST_ASSERT_FALSE(search_matches(&safari, "safaris"));
  TEST_ASSERT_FALSE(search_matches(&safari, "sfr"));
}

static void matches_the_start_of_the_pid(void)
{
  TEST_ASSERT_TRUE(search_matches(&safari, "1"));
  TEST_ASSERT_TRUE(search_matches(&safari, "1490"));
  TEST_ASSERT_FALSE(search_matches(&safari, "490"));
  TEST_ASSERT_FALSE(search_matches(&safari, "14900"));
}

static void matches_a_full_status_word(void)
{
  const char states[] = {'R', 'S', 'T', 't', 'D', 'Z', 'I', '?'};
  const char *words[] = {
      "running", "sleeping", "stopped", "stopped",
      "waiting", "zombie",   "idle",    "unknown",
  };

  for (int i = 0; i < 8; i++)
  {
    Process process = {.pid = 7, .state = states[i], .name = "node"};

    for (int j = 0; j < 8; j++)
    {
      bool same = strcmp(words[i], words[j]) == 0;

      TEST_ASSERT_EQUAL_INT(same, search_matches(&process, words[j]));
    }
  }
}

static void ignores_case_in_a_status(void)
{
  const Process process = {.pid = 7, .state = 'T', .name = "node"};

  TEST_ASSERT_TRUE(search_matches(&process, "Stopped"));
  TEST_ASSERT_TRUE(search_matches(&process, "STOPPED"));
}

static void prefers_the_status_over_the_name(void)
{
  const Process process = {.pid = 7, .state = 'S', .name = "runningboardd"};

  TEST_ASSERT_FALSE(search_matches(&process, "running"));
  TEST_ASSERT_TRUE(search_matches(&process, "runnin"));
  TEST_ASSERT_TRUE(search_matches(&process, "runningb"));
}

static void treats_a_partial_status_as_a_name(void)
{
  const Process node = {.pid = 7, .state = 'S', .name = "node"};
  const Process sleep = {.pid = 8, .state = 'S', .name = "sleep"};

  TEST_ASSERT_FALSE(search_matches(&node, "sleep"));
  TEST_ASSERT_TRUE(search_matches(&sleep, "sleep"));
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(matches_everything_when_empty);
  RUN_TEST(matches_any_part_of_the_name);
  RUN_TEST(ignores_case);
  RUN_TEST(rejects_other_names);
  RUN_TEST(matches_the_start_of_the_pid);
  RUN_TEST(matches_a_full_status_word);
  RUN_TEST(ignores_case_in_a_status);
  RUN_TEST(prefers_the_status_over_the_name);
  RUN_TEST(treats_a_partial_status_as_a_name);
  return UNITY_END();
}
