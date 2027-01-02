#include "ui/draw.h"

#include <string.h>
#include <termbox2.h>

#include "ui/theme.h"

#define GLYPH_HORIZONTAL   0x2500
#define GLYPH_HEAVY_LINE   0x2501
#define GLYPH_VERTICAL     0x2502
#define GLYPH_TOP_LEFT     0x256D
#define GLYPH_TOP_RIGHT    0x256E
#define GLYPH_BOTTOM_LEFT  0x2570
#define GLYPH_BOTTOM_RIGHT 0x256F
#define GLYPH_FULL_BLOCK   0x2588
#define GLYPH_LOWER_BLOCK  0x2581
#define GLYPH_HALF_BLOCK   0x2584
#define GLYPH_DOT          0x25CF

#define CLUSTER_SIZE 8

static bool truecolor = true;

static int cube_level(int channel)
{
  if (channel < 48)
  {
    return 0;
  }

  if (channel < 115)
  {
    return 1;
  }

  return (channel - 35) / 40;
}

static int cube_value(int level)
{
  return level == 0 ? 0 : 55 + (level * 40);
}

static int distance(int r1, int g1, int b1, int r2, int g2, int b2)
{
  return ((r1 - r2) * (r1 - r2)) + ((g1 - g2) * (g1 - g2)) +
         ((b1 - b2) * (b1 - b2));
}

static uintattr_t palette_index(uint32_t rgb)
{
  int red = (int)((rgb >> 16U) & 0xFFU);
  int green = (int)((rgb >> 8U) & 0xFFU);
  int blue = (int)(rgb & 0xFFU);

  int r = cube_level(red);
  int g = cube_level(green);
  int b = cube_level(blue);
  int cube = 16 + (36 * r) + (6 * g) + b;
  int cube_distance =
      distance(red, green, blue, cube_value(r), cube_value(g), cube_value(b));

  int average = (red + green + blue) / 3;
  int gray = average < 8 ? 0 : (average - 8) / 10;

  if (gray > 23)
  {
    gray = 23;
  }

  int gray_value = 8 + (gray * 10);
  int gray_distance =
      distance(red, green, blue, gray_value, gray_value, gray_value);

  return gray_distance < cube_distance ? 232 + gray : cube;
}

static uintattr_t attribute(uint32_t color)
{
  uintattr_t style = (color & DRAW_BOLD) != 0 ? TB_BOLD : 0;
  uint32_t rgb = color & 0xFFFFFFU;

  if (truecolor)
  {
    return rgb | style;
  }

  return palette_index(rgb) | style;
}

static void put(int x, int y, uint32_t glyph, uint32_t foreground,
                uint32_t background)
{
  struct tb_cell *left = NULL;

  if (tb_get_cell(x - 1, y, 1, &left) == TB_OK && tb_wcwidth(left->ch) == 2)
  {
    tb_set_cell(x - 1, y, ' ', left->fg, left->bg);
  }

  tb_set_cell(x, y, glyph, attribute(foreground), attribute(background));
}

void draw_set_truecolor(bool enabled)
{
  truecolor = enabled;
}

int draw_width(void)
{
  return tb_width();
}

int draw_height(void)
{
  return tb_height();
}

void draw_clear(uint32_t background)
{
  tb_set_clear_attrs(attribute(THEME_FOREGROUND), attribute(background));
  tb_clear();
}

void draw_fill(int x, int y, int width, int height, uint32_t background)
{
  for (int row = 0; row < height; row++)
  {
    for (int column = 0; column < width; column++)
    {
      put(x + column, y + row, ' ', THEME_FOREGROUND, background);
    }
  }
}

static bool is_between(uint32_t glyph, uint32_t first, uint32_t last)
{
  if (glyph < first)
  {
    return false;
  }

  return glyph <= last;
}

static bool is_invisible(uint32_t glyph)
{
  if (is_between(glyph, 0x200B, 0x200F) || is_between(glyph, 0x202A, 0x202E))
  {
    return true;
  }

  if (is_between(glyph, 0xFE00, 0xFE0F) || is_between(glyph, 0x1F3FB, 0x1F3FF))
  {
    return true;
  }

  return false;
}

static int next_glyph(const char *text, uint32_t *glyph, int *width)
{
  int length = tb_utf8_char_to_unicode(glyph, text);

  if (length <= 0)
  {
    return 0;
  }

  if (is_invisible(*glyph))
  {
    *glyph = 0;
    *width = 0;
    return length;
  }

  if (!tb_iswprint(*glyph))
  {
    *glyph = '?';
  }

  *width = tb_wcwidth(*glyph);
  return length;
}

int draw_text(int x, int y, int max_width, uint32_t foreground,
              uint32_t background, const char *text)
{
  int width = 0;
  int last_x = x;

  while (*text != '\0')
  {
    uint32_t glyph = 0;
    int glyph_width = 0;
    int length = next_glyph(text, &glyph, &glyph_width);

    if (length == 0 || width + glyph_width > max_width)
    {
      break;
    }

    if (glyph_width > 0)
    {
      last_x = x + width;

      if (glyph_width == 2)
      {
        put(last_x + 1, y, ' ', foreground, background);
      }

      put(last_x, y, glyph, foreground, background);
    }
    else if (glyph != 0 && width > 0)
    {
      tb_extend_cell(last_x, y, glyph);
    }

    text += length;
    width += glyph_width;
  }

  return width;
}

int draw_text_width(const char *text)
{
  int width = 0;

  while (*text != '\0')
  {
    uint32_t glyph = 0;
    int glyph_width = 0;
    int length = next_glyph(text, &glyph, &glyph_width);

    if (length == 0)
    {
      break;
    }

    text += length;
    width += glyph_width;
  }

  return width;
}

int draw_text_clipped(int x, int y, int max_width, uint32_t foreground,
                      uint32_t background, const char *text)
{
  if (draw_text_width(text) <= max_width)
  {
    return draw_text(x, y, max_width, foreground, background, text);
  }

  int written = draw_text(x, y, max_width - 1, foreground, background, text);

  put(x + written, y, 0x2026, foreground, background);
  return written + 1;
}

void draw_hline(int x, int y, int width, uint32_t color, uint32_t background)
{
  for (int i = 0; i < width; i++)
  {
    put(x + i, y, GLYPH_HORIZONTAL, color, background);
  }
}

void draw_box(int x, int y, int width, int height, uint32_t border)
{
  draw_fill(x, y, width, height, THEME_BACKGROUND);
  draw_hline(x + 1, y, width - 2, border, THEME_BACKGROUND);
  draw_hline(x + 1, y + height - 1, width - 2, border, THEME_BACKGROUND);

  for (int row = 1; row < height - 1; row++)
  {
    put(x, y + row, GLYPH_VERTICAL, border, THEME_BACKGROUND);
    put(x + width - 1, y + row, GLYPH_VERTICAL, border, THEME_BACKGROUND);
  }

  put(x, y, GLYPH_TOP_LEFT, border, THEME_BACKGROUND);
  put(x + width - 1, y, GLYPH_TOP_RIGHT, border, THEME_BACKGROUND);
  put(x, y + height - 1, GLYPH_BOTTOM_LEFT, border, THEME_BACKGROUND);
  put(x + width - 1, y + height - 1, GLYPH_BOTTOM_RIGHT, border,
      THEME_BACKGROUND);
}

void draw_card(int x, int y, int width, int height, const char *title)
{
  draw_box(x, y, width, height, THEME_BORDER);

  if (title != NULL)
  {
    put(x + 2, y, ' ', THEME_MUTED, THEME_BACKGROUND);

    int written =
        draw_text(x + 3, y, width - 6, THEME_MUTED, THEME_BACKGROUND, title);

    put(x + 3 + written, y, ' ', THEME_MUTED, THEME_BACKGROUND);
  }
}

void draw_progress(int x, int y, int width, double fraction, uint32_t color,
                   uint32_t background)
{
  uint32_t track = background == THEME_TRACK ? THEME_OVERLAY : THEME_TRACK;
  int filled = (int)((fraction * width) + 0.5);

  if (filled == 0 && fraction >= 0.01)
  {
    filled = 1;
  }

  for (int i = 0; i < width; i++)
  {
    put(x + i, y, GLYPH_HEAVY_LINE, i < filled ? color : track, background);
  }
}

static uint32_t blend(uint32_t dark, uint32_t light, int step, int steps)
{
  uint32_t color = 0;

  for (uint32_t shift = 0; shift <= 16; shift += 8)
  {
    int from = (int)((dark >> shift) & 0xFFU);
    int to = (int)((light >> shift) & 0xFFU);

    color |= (uint32_t)(from + ((to - from) * step / steps)) << shift;
  }

  return color;
}

static int bar_eighths(double value, double max, int height)
{
  if (value <= 0.0 || max <= 0.0)
  {
    return 0;
  }

  int eighths = (int)((value / max * height * 8) + 0.5);

  return eighths > 0 ? eighths : 1;
}

void draw_bars(int x, int y, int height, const double *values, int count,
               double max, uint32_t dark, uint32_t light)
{
  int steps = height > 1 ? height - 1 : 1;

  for (int i = 0; i < count; i++)
  {
    int eighths = bar_eighths(values[i], max, height);
    int bar_x = x + (i * 2);

    if (eighths == 0)
    {
      put(bar_x, y + height - 1, GLYPH_LOWER_BLOCK, THEME_TRACK,
          THEME_BACKGROUND);
    }

    for (int row = 0; row < height && eighths > row * 8; row++)
    {
      int filled = eighths - (row * 8);
      uint32_t glyph =
          filled >= 8 ? GLYPH_FULL_BLOCK : GLYPH_LOWER_BLOCK + filled - 1;

      put(bar_x, y + height - 1 - row, glyph, blend(dark, light, row, steps),
          THEME_BACKGROUND);
    }
  }
}

int draw_badge(int x, int y, const char *text, uint32_t foreground,
               uint32_t background)
{
  put(x, y, ' ', foreground, background);

  int width = draw_text(x + 1, y, 64, foreground, background, text);

  put(x + 1 + width, y, ' ', foreground, background);
  return width + 2;
}

int draw_key_hint(int x, int y, const char *key, const char *label)
{
  int key_width = draw_badge(x, y, key, THEME_FOREGROUND, THEME_SURFACE);
  int label_width = draw_text(x + key_width + 1, y, 64, THEME_SUBTLE,
                              THEME_BACKGROUND, label);

  return key_width + 1 + label_width + 3;
}

int draw_key_hint_width(const char *key, const char *label)
{
  return draw_text_width(key) + 3 + draw_text_width(label);
}

void draw_dot(int x, int y, uint32_t color, uint32_t background)
{
  put(x, y, GLYPH_DOT, color, background);
}

void draw_skeleton(int x, int y, int width, int frame, uint32_t background)
{
  int highlight = (frame * 2) % (width + 24);

  for (int i = 0; i < width; i++)
  {
    int offset = i - highlight + 12;
    uint32_t color = offset > -5 && offset < 5 ? THEME_SHIMMER : THEME_SKELETON;

    put(x + i, y, GLYPH_HALF_BLOCK, color, background);
  }
}

static void recolor(int x, int y, const struct tb_cell *cell, uint32_t color)
{
  uintattr_t foreground = attribute(color);
  uintattr_t background = attribute(THEME_BACKGROUND);

  if (cell->nech == 0)
  {
    tb_set_cell(x, y, cell->ch, foreground, background);
    return;
  }

  uint32_t cluster[CLUSTER_SIZE];
  size_t length = cell->nech < CLUSTER_SIZE ? cell->nech : CLUSTER_SIZE;

  memcpy(cluster, cell->ech, length * sizeof(uint32_t));
  tb_set_cell_ex(x, y, cluster, length, foreground, background);
}

void draw_dim(uint32_t color)
{
  int width = tb_width();
  int height = tb_height();

  for (int y = 0; y < height; y++)
  {
    for (int x = 0; x < width; x++)
    {
      struct tb_cell *cell = NULL;

      if (tb_get_cell(x, y, 1, &cell) == TB_OK && cell != NULL)
      {
        recolor(x, y, cell, color);
      }
    }
  }
}

void draw_present(void)
{
  tb_present();
}
