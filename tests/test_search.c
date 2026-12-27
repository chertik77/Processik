#include "search.h"
#include "test.h"

static const Process safari = {.pid = 1490, .name = "Safari"};

static void matches_everything_when_empty(void)
{
  CHECK(search_matches(&safari, ""));
}

static void matches_any_part_of_the_name(void)
{
  CHECK(search_matches(&safari, "Safari"));
  CHECK(search_matches(&safari, "Saf"));
  CHECK(search_matches(&safari, "far"));
  CHECK(search_matches(&safari, "ari"));
}

static void ignores_case(void)
{
  CHECK(search_matches(&safari, "SAFARI"));
  CHECK(search_matches(&safari, "safari"));
}

static void rejects_other_names(void)
{
  CHECK(!search_matches(&safari, "finder"));
  CHECK(!search_matches(&safari, "safaris"));
  CHECK(!search_matches(&safari, "sfr"));
}

static void matches_the_start_of_the_pid(void)
{
  CHECK(search_matches(&safari, "1"));
  CHECK(search_matches(&safari, "1490"));
  CHECK(!search_matches(&safari, "490"));
  CHECK(!search_matches(&safari, "14900"));
}

int main(void)
{
  RUN(matches_everything_when_empty);
  RUN(matches_any_part_of_the_name);
  RUN(ignores_case);
  RUN(rejects_other_names);
  RUN(matches_the_start_of_the_pid);
  return test_finish("search");
}
