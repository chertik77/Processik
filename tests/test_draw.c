#include <termbox2.h>

#include "support/terminal.h"
#include "test.h"
#include "ui/draw.h"
#include "ui/theme.h"

#define BG THEME_BACKGROUND

static void expect_row(int y, const char *text)
{
  int found_x = -1;
  int found_y = -1;

  CHECK(terminal_find(text, &found_x, &found_y));
  CHECK_INT(found_x, 0);
  CHECK_INT(found_y, y);
}

static void reports_the_terminal_size(void)
{
  CHECK_INT(draw_width(), 40);
  CHECK_INT(draw_height(), 12);
}

static void clears_and_fills_with_a_background(void)
{
  draw_clear(BG);
  CHECK_INT(terminal_background(0, 0), BG);
  draw_fill(1, 1, 2, 2, THEME_SURFACE);
  CHECK_INT(terminal_background(1, 1), THEME_SURFACE);
  CHECK_INT(terminal_background(2, 2), THEME_SURFACE);
  CHECK_INT(terminal_background(3, 1), BG);
  CHECK_INT(terminal_background(1, 3), BG);
}

static void writes_text_up_to_the_limit(void)
{
  draw_clear(BG);
  CHECK_INT(draw_text(0, 0, 10, THEME_GREEN | DRAW_BOLD, BG, "caf\u00E9"), 4);
  expect_row(0, "caf\u00E9 ");
  CHECK_INT(terminal_foreground(0, 0), THEME_GREEN | TB_BOLD);
  CHECK_INT(draw_text(0, 1, 3, THEME_GREEN, BG, "longer"), 3);
  expect_row(1, "lon ");
}

static void replaces_control_characters(void)
{
  draw_clear(BG);
  CHECK_INT(draw_text(0, 0, 10, THEME_GREEN, BG, "a\tb\x7F"), 4);
  expect_row(0, "a?b?");
}

static void stops_at_text_cut_inside_a_character(void)
{
  const char cut[] = "ab\xE2";

  draw_clear(BG);
  CHECK_INT(draw_text_width("ab\u2026"), 3);
  CHECK_INT(draw_text_width(cut), 2);
  CHECK_INT(draw_text(0, 0, 10, THEME_GREEN, BG, cut), 2);
  expect_row(0, "ab ");
}

static void clips_long_text_with_an_ellipsis(void)
{
  draw_clear(BG);
  draw_text_clipped(0, 0, 5, THEME_GREEN, BG, "exact");
  draw_text_clipped(0, 1, 5, THEME_GREEN, BG, "longer");
  expect_row(0, "exact ");
  expect_row(1, "long\u2026 ");
}

static void draws_a_box_with_round_corners(void)
{
  draw_clear(BG);
  draw_box(0, 0, 4, 3, THEME_DIM);
  expect_row(0, "\u256D\u2500\u2500\u256E");
  expect_row(1, "\u2502  \u2502");
  expect_row(2, "\u2570\u2500\u2500\u256F");
  CHECK_INT(terminal_foreground(0, 0), THEME_DIM);
}

static void draws_a_card_with_an_optional_title(void)
{
  draw_clear(BG);
  draw_card(0, 0, 12, 3, "CPU");
  draw_card(0, 4, 6, 3, NULL);
  expect_row(0, "\u256D\u2500 CPU \u2500\u2500\u2500\u2500\u256E");
  expect_row(4, "\u256D\u2500\u2500\u2500\u2500\u256E");
}

static void fills_progress_in_eighths(void)
{
  draw_clear(BG);
  draw_progress(0, 0, 4, 0.5, THEME_ACCENT, BG);
  draw_progress(0, 1, 4, 0.3, THEME_ACCENT, BG);
  expect_row(0, "\u2588\u2588  ");
  expect_row(1, "\u2588\u258E  ");
  CHECK_INT(terminal_background(1, 1), THEME_TRACK);
  CHECK_INT(terminal_foreground(1, 1), THEME_ACCENT);
}

static void keeps_progress_inside_the_bar(void)
{
  draw_clear(BG);
  draw_progress(0, 0, 3, 7.0, THEME_ACCENT, BG);
  draw_progress(0, 1, 3, -1.0, THEME_ACCENT, BG);
  expect_row(0, "\u2588\u2588\u2588 ");
  CHECK_INT(terminal_glyph(0, 1), ' ');
  CHECK_INT(terminal_background(0, 1), THEME_TRACK);
}

static void draws_a_sparkline(void)
{
  const double values[4] = {0.0, 0.5, 1.0, 9.0};
  const double negative[1] = {-1.0};

  draw_clear(BG);
  draw_sparkline(0, 0, values, 4, THEME_ACCENT, BG);
  draw_sparkline(0, 1, negative, 1, THEME_ACCENT, BG);
  expect_row(0, "\u2581\u2585\u2588\u2588");
  CHECK_INT(terminal_glyph(0, 1), 0x2581);
}

static void draws_a_chart_from_the_right(void)
{
  const double values[4] = {25.0, 50.0, 100.0, 400.0};

  draw_clear(BG);
  draw_chart(0, 0, 6, 2, values, 4, 100.0, THEME_BLUE);
  expect_row(0, "    \u2588\u2588");
  expect_row(1, "\u2581\u2581\u2584\u2588\u2588\u2588");
  CHECK_INT(terminal_foreground(0, 1), THEME_SKELETON);
  CHECK_INT(terminal_foreground(2, 1), THEME_BLUE);
}

static void draws_a_flat_chart_without_a_maximum(void)
{
  const double values[3] = {1.0, 2.0, 3.0};

  draw_clear(BG);
  draw_chart(0, 0, 3, 2, values, 3, 0.0, THEME_BLUE);
  expect_row(1, "\u2581\u2581\u2581");
  CHECK_INT(terminal_foreground(2, 1), THEME_SKELETON);
}

static void draws_badges_and_key_hints(void)
{
  draw_clear(BG);
  CHECK_INT(draw_badge(0, 0, "ok", THEME_GREEN, THEME_SURFACE), 4);
  CHECK_INT(terminal_background(0, 0), THEME_SURFACE);
  CHECK_INT(terminal_background(3, 0), THEME_SURFACE);
  CHECK_INT(terminal_background(4, 0), BG);
  CHECK_INT(draw_key_hint(0, 1, "esc", "close"), 14);
  CHECK_INT(draw_key_hint_width("esc", "close"), 11);
  expect_row(1, " esc  close");
}

static void draws_dots_and_spinner_frames(void)
{
  draw_clear(BG);
  draw_dot(0, 0, THEME_RED, BG);
  draw_spinner(1, 0, 0, THEME_ACCENT, BG);
  draw_spinner(2, 0, 19, THEME_ACCENT, BG);
  expect_row(0, "\u25CF\u280B\u280F");
}

static void moves_a_highlight_across_the_skeleton(void)
{
  draw_clear(BG);
  draw_skeleton(0, 0, 10, 0, BG);
  CHECK_INT(terminal_foreground(0, 0), THEME_SKELETON);
  draw_skeleton(0, 0, 10, 8, BG);
  CHECK_INT(terminal_foreground(0, 0), THEME_SHIMMER);
  CHECK_INT(terminal_foreground(8, 0), THEME_SHIMMER);
  CHECK_INT(terminal_foreground(9, 0), THEME_SKELETON);
}

static void dims_everything_but_keeps_the_text(void)
{
  draw_clear(BG);
  draw_text(0, 0, 10, THEME_RED, THEME_SURFACE, "text");
  draw_dim(THEME_OVERLAY);
  expect_row(0, "text");
  CHECK_INT(terminal_foreground(0, 0), THEME_OVERLAY);
  CHECK_INT(terminal_background(0, 0), BG);
}

static void presents_the_drawn_cells(void)
{
  struct tb_cell *cell = NULL;

  draw_clear(BG);
  draw_text(0, 0, 1, THEME_RED, BG, "x");
  draw_present();
  CHECK_INT(tb_get_cell(0, 0, 0, &cell), TB_OK);
  CHECK_INT(cell != NULL ? cell->ch : 0, 'x');
}

static uint32_t palette_color(uint32_t color)
{
  draw_dot(0, 0, color, BG);
  return terminal_foreground(0, 0);
}

static void picks_the_nearest_palette_color(void)
{
  tb_set_output_mode(TB_OUTPUT_256);
  draw_set_truecolor(false);

  CHECK_INT(palette_color(0x000000), 16);
  CHECK_INT(palette_color(0xFF0000), 196);
  CHECK_INT(palette_color(0x5F5F00), 58);
  CHECK_INT(palette_color(0xFFFFFF), 231);
  CHECK_INT(palette_color(0x808080), 244);
  CHECK_INT(palette_color(THEME_ACCENT), 141);
  CHECK_INT(palette_color(THEME_ACCENT | DRAW_BOLD), 141U | TB_BOLD);
  CHECK_INT(terminal_background(0, 0), 232);

  tb_set_output_mode(TB_OUTPUT_TRUECOLOR);
  draw_set_truecolor(true);
}

int main(void)
{
  terminal_open(40, 12);
  RUN(reports_the_terminal_size);
  RUN(clears_and_fills_with_a_background);
  RUN(writes_text_up_to_the_limit);
  RUN(replaces_control_characters);
  RUN(stops_at_text_cut_inside_a_character);
  RUN(clips_long_text_with_an_ellipsis);
  RUN(draws_a_box_with_round_corners);
  RUN(draws_a_card_with_an_optional_title);
  RUN(fills_progress_in_eighths);
  RUN(keeps_progress_inside_the_bar);
  RUN(draws_a_sparkline);
  RUN(draws_a_chart_from_the_right);
  RUN(draws_a_flat_chart_without_a_maximum);
  RUN(draws_badges_and_key_hints);
  RUN(draws_dots_and_spinner_frames);
  RUN(moves_a_highlight_across_the_skeleton);
  RUN(dims_everything_but_keeps_the_text);
  RUN(presents_the_drawn_cells);
  RUN(picks_the_nearest_palette_color);
  terminal_close();
  return test_finish("draw");
}
