#include "terminal.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termbox2.h>
#include <unistd.h>

#ifdef __APPLE__
#include <util.h>
#else
#include <pty.h>
#endif

#include "ui/draw.h"

static int controller;
static int device;
static int discarded;

void terminal_open(int width, int height)
{
  struct winsize size = {
      .ws_row = (unsigned short)height,
      .ws_col = (unsigned short)width,
  };

  discarded = open("/dev/null", O_WRONLY);
  setenv("TERM", "xterm-256color", 1);

  if (openpty(&controller, &device, NULL, NULL, &size) != 0 ||
      tb_init_rwfd(device, discarded) != TB_OK)
  {
    fprintf(stderr, "failed to open a pseudo-terminal\n");
    exit(EXIT_FAILURE);
  }

  tb_set_output_mode(TB_OUTPUT_TRUECOLOR);
  draw_set_truecolor(true);
}

void terminal_close(void)
{
  tb_shutdown();
  close(discarded);
  close(device);
  close(controller);
}

static struct tb_cell cell_at(int x, int y)
{
  struct tb_cell empty = {0};
  struct tb_cell *cell = NULL;

  if (tb_get_cell(x, y, 1, &cell) != TB_OK || cell == NULL)
  {
    return empty;
  }

  return *cell;
}

uint32_t terminal_glyph(int x, int y)
{
  return cell_at(x, y).ch;
}

uint32_t terminal_foreground(int x, int y)
{
  return cell_at(x, y).fg;
}

uint32_t terminal_background(int x, int y)
{
  return cell_at(x, y).bg;
}

static bool starts_at(const char *text, int x, int y)
{
  while (*text != '\0')
  {
    uint32_t glyph = 0;
    int length = tb_utf8_char_to_unicode(&glyph, text);

    if (length <= 0 || terminal_glyph(x, y) != glyph)
    {
      return false;
    }

    text += length;
    x++;
  }

  return true;
}

bool terminal_find(const char *text, int *x, int *y)
{
  for (int row = 0; row < tb_height(); row++)
  {
    for (int column = 0; column < tb_width(); column++)
    {
      if (starts_at(text, column, row))
      {
        *x = column;
        *y = row;
        return true;
      }
    }
  }

  return false;
}

uint32_t terminal_color_of(const char *text)
{
  int x = 0;
  int y = 0;

  if (!terminal_find(text, &x, &y))
  {
    return 0;
  }

  return terminal_foreground(x, y) & TERMINAL_COLOR;
}

const char *terminal_text(void)
{
  static char text[65536];
  size_t length = 0;

  for (int y = 0; y < tb_height(); y++)
  {
    for (int x = 0; x < tb_width() && length + 8 < sizeof(text); x++)
    {
      length +=
          (size_t)tb_utf8_unicode_to_char(text + length, terminal_glyph(x, y));
    }

    text[length] = '\n';
    length++;
  }

  text[length] = '\0';
  return text;
}
