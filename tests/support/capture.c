#include "capture.h"

#include <stdlib.h>
#include <unistd.h>

static FILE *captured;
static FILE *replacement;
static int original;

void capture_start(FILE *stream)
{
  captured = stream;
  replacement = tmpfile();

  if (replacement == NULL)
  {
    perror("tmpfile");
    exit(EXIT_FAILURE);
  }

  fflush(stream);
  original = dup(fileno(stream));
  dup2(fileno(replacement), fileno(stream));
}

const char *capture_stop(void)
{
  static char text[4096];

  fflush(captured);
  dup2(original, fileno(captured));
  close(original);
  fseek(replacement, 0, SEEK_SET);

  size_t length = fread(text, 1, sizeof(text) - 1, replacement);

  text[length] = '\0';
  fclose(replacement);
  return text;
}
