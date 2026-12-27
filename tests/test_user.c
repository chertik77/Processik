#include <pwd.h>
#include <unistd.h>

#include "test.h"
#include "user.h"

#define UNUSED_UID 3999999999U

static void finds_the_name_of_a_user(void)
{
  char name[64];
  const struct passwd *entry = getpwuid(getuid());

  user_name(getuid(), name, sizeof(name));
  CHECK(entry != NULL);
  CHECK_TEXT(name, entry != NULL ? entry->pw_name : "");
  user_name(0, name, sizeof(name));
  CHECK_TEXT(name, "root");
}

static void shows_the_id_of_an_unknown_user(void)
{
  char name[64];

  user_name(UNUSED_UID, name, sizeof(name));
  CHECK_TEXT(name, "3999999999");
}

int main(void)
{
  RUN(finds_the_name_of_a_user);
  RUN(shows_the_id_of_an_unknown_user);
  return test_finish("user");
}
