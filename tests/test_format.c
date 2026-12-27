#include "format.h"
#include "test.h"

static const char *format(unsigned long long bytes)
{
  static char text[16];

  format_bytes(bytes, text, sizeof(text));
  return text;
}

static void shows_small_sizes_in_bytes(void)
{
  CHECK_TEXT(format(0), "0B");
  CHECK_TEXT(format(1023), "1023B");
}

static void picks_the_largest_fitting_unit(void)
{
  CHECK_TEXT(format(1024), "1.0K");
  CHECK_TEXT(format(1536), "1.5K");
  CHECK_TEXT(format(1024ULL * 1024), "1.0M");
  CHECK_TEXT(format(1024ULL * 1024 * 1024 * 3 / 2), "1.5G");
  CHECK_TEXT(format(1024ULL * 1024 * 1024 * 1024), "1.0T");
}

static void stops_at_terabytes(void)
{
  CHECK_TEXT(format(1024ULL * 1024 * 1024 * 1024 * 2048), "2048.0T");
}

static void never_writes_past_the_buffer(void)
{
  char text[4] = "abc";

  format_bytes(1023, text, sizeof(text));
  CHECK_TEXT(text, "102");
}

int main(void)
{
  RUN(shows_small_sizes_in_bytes);
  RUN(picks_the_largest_fitting_unit);
  RUN(stops_at_terabytes);
  RUN(never_writes_past_the_buffer);
  return test_finish("format");
}
