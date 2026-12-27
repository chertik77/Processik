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

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(matches_everything_when_empty);
  RUN_TEST(matches_any_part_of_the_name);
  RUN_TEST(ignores_case);
  RUN_TEST(rejects_other_names);
  RUN_TEST(matches_the_start_of_the_pid);
  return UNITY_END();
}
