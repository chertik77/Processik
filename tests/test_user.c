#include <pwd.h>
#include <unistd.h>
#include <unity.h>

#include "user.h"

#define UNUSED_UID 3999999999U

static void finds_the_name_of_a_user(void)
{
  char name[64];
  const struct passwd *entry = getpwuid(getuid());

  user_name(getuid(), name, sizeof(name));
  TEST_ASSERT_NOT_NULL(entry);
  TEST_ASSERT_EQUAL_STRING(entry != NULL ? entry->pw_name : "", name);
  user_name(0, name, sizeof(name));
  TEST_ASSERT_EQUAL_STRING("root", name);
}

static void shows_the_id_of_an_unknown_user(void)
{
  char name[64];

  user_name(UNUSED_UID, name, sizeof(name));
  TEST_ASSERT_EQUAL_STRING("3999999999", name);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(finds_the_name_of_a_user);
  RUN_TEST(shows_the_id_of_an_unknown_user);
  return UNITY_END();
}
