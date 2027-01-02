#include "format.h"

#include <stdio.h>

void format_bytes(unsigned long long bytes, char *out, size_t out_size)
{
  const char *units = "BKMGT";
  double value = (double)bytes;
  int unit = 0;

  while (value >= 1024 && unit < 4)
  {
    value = value / 1024;
    unit++;
  }

  if (unit == 0)
  {
    snprintf(out, out_size, "%lluB", bytes);
  }
  else
  {
    snprintf(out, out_size, "%.1f%c", value, units[unit]);
  }
}

void format_percent(double percent, char *out, size_t out_size)
{
  int decimals = percent < 999.95 ? 1 : 0;

  snprintf(out, out_size, "%.*f%%", decimals, percent);
}
