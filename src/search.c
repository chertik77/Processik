#include "search.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

static bool contains_ignoring_case(const char *text, const char *needle)
{
  size_t needle_length = strlen(needle);

  for (size_t start = 0; text[start] != '\0'; start++)
  {
    size_t i = 0;

    while (i < needle_length && text[start + i] != '\0' &&
           tolower((unsigned char)text[start + i]) ==
               tolower((unsigned char)needle[i]))
    {
      i++;
    }

    if (i == needle_length)
    {
      return true;
    }
  }

  return false;
}

static bool is_status(const char *text)
{
  const char *states = "RSTDZI?";

  for (size_t i = 0; states[i] != '\0'; i++)
  {
    if (strcasecmp(process_state_label(states[i]), text) == 0)
    {
      return true;
    }
  }

  return false;
}

bool search_matches(const Process *process, const char *query)
{
  if (query[0] == '\0')
  {
    return true;
  }

  if (is_status(query))
  {
    return strcasecmp(process_state_label(process->state), query) == 0;
  }

  if (contains_ignoring_case(process->name, query))
  {
    return true;
  }

  char pid[16];

  snprintf(pid, sizeof(pid), "%d", process->pid);

  if (strncmp(pid, query, strlen(query)) == 0)
  {
    return true;
  }

  return false;
}
