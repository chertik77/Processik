#include <stdbool.h>
#include <termbox2.h>
#include <unity.h>

#include "support/terminal.h"
#include "ui/draw.h"
#include "ui/theme.h"

#define BG THEME_BACKGROUND

static void expect_row(int y, const char *text)
{
  int found_x = -1;
  int found_y = -1;

  TEST_ASSERT_TRUE(terminal_find(text, &found_x, &found_y));
  TEST_ASSERT_EQUAL_INT(0, found_x);
  TEST_ASSERT_EQUAL_INT(y, found_y);
}

static void reports_the_terminal_size(void)
{
  TEST_ASSERT_EQUAL_INT(40, draw_width());
  TEST_ASSERT_EQUAL_INT(12, draw_height());
}

static void clears_and_fills_with_a_background(void)
{
  draw_clear(BG);
  TEST_ASSERT_EQUAL_HEX32(BG, terminal_background(0, 0));
  draw_fill(1, 1, 2, 2, THEME_SURFACE);
  TEST_ASSERT_EQUAL_HEX32(THEME_SURFACE, terminal_background(1, 1));
  TEST_ASSERT_EQUAL_HEX32(THEME_SURFACE, terminal_background(2, 2));
  TEST_ASSERT_EQUAL_HEX32(BG, terminal_background(3, 1));
  TEST_ASSERT_EQUAL_HEX32(BG, terminal_background(1, 3));
}

static void writes_text_up_to_the_limit(void)
{
  draw_clear(BG);
  TEST_ASSERT_EQUAL_INT(
      4, draw_text(0, 0, 10, THEME_GREEN | DRAW_BOLD, BG, "caf\u00E9"));
  expect_row(0, "caf\u00E9 ");
  TEST_ASSERT_EQUAL_HEX32(THEME_GREEN | TB_BOLD, terminal_foreground(0, 0));
  TEST_ASSERT_EQUAL_INT(3, draw_text(0, 1, 3, THEME_GREEN, BG, "longer"));
  expect_row(1, "lon ");
}

static void replaces_control_characters(void)
{
  draw_clear(BG);
  TEST_ASSERT_EQUAL_INT(4, draw_text(0, 0, 10, THEME_GREEN, BG, "a\tb\x7F"));
  expect_row(0, "a?b?");
}

static void stops_at_text_cut_inside_a_character(void)
{
  const char cut[] = "ab\xE2";

  draw_clear(BG);
  TEST_ASSERT_EQUAL_INT(3, draw_text_width("ab\u2026"));
  TEST_ASSERT_EQUAL_INT(2, draw_text_width(cut));
  TEST_ASSERT_EQUAL_INT(2, draw_text(0, 0, 10, THEME_GREEN, BG, cut));
  expect_row(0, "ab ");
}

static void gives_wide_characters_two_columns(void)
{
  const char *name = "\u65E5\u672Cgo";

  draw_clear(BG);
  TEST_ASSERT_EQUAL_INT(6, draw_text_width(name));
  TEST_ASSERT_EQUAL_INT(6, draw_text(0, 0, 10, THEME_GREEN, BG, name));
  TEST_ASSERT_EQUAL_HEX32(0x65E5, terminal_glyph(0, 0));
  TEST_ASSERT_EQUAL_HEX32(' ', terminal_glyph(1, 0));
  TEST_ASSERT_EQUAL_HEX32(0x672C, terminal_glyph(2, 0));
  TEST_ASSERT_EQUAL_HEX32('g', terminal_glyph(4, 0));
  TEST_ASSERT_EQUAL_INT(2, draw_text(0, 1, 3, THEME_GREEN, BG, name));
  TEST_ASSERT_EQUAL_HEX32(' ', terminal_glyph(2, 1));
  draw_text_clipped(0, 2, 5, THEME_GREEN, BG, name);
  TEST_ASSERT_EQUAL_HEX32(0x2026, terminal_glyph(4, 2));
}

static void clears_wide_characters_cut_in_half(void)
{
  draw_clear(BG);
  draw_text(0, 0, 10, THEME_GREEN, BG, "\u65E5\u672C");
  draw_text(1, 0, 1, THEME_GREEN, BG, "a");
  TEST_ASSERT_EQUAL_HEX32(' ', terminal_glyph(0, 0));
  TEST_ASSERT_EQUAL_HEX32('a', terminal_glyph(1, 0));
  TEST_ASSERT_EQUAL_HEX32(0x672C, terminal_glyph(2, 0));
}

static void expect_accent(int x, int y, uint32_t accent)
{
  struct tb_cell *cell = NULL;

  TEST_ASSERT_EQUAL_INT(TB_OK, tb_get_cell(x, y, 1, &cell));
  TEST_ASSERT_EQUAL_INT(2, cell->nech);
  TEST_ASSERT_EQUAL_HEX32(accent, cell->ech[1]);
}

static void keeps_accents_on_their_letter(void)
{
  const char *name = "Cafe\u0301";

  draw_clear(BG);
  TEST_ASSERT_EQUAL_INT(4, draw_text_width(name));
  TEST_ASSERT_EQUAL_INT(4, draw_text(0, 0, 4, THEME_GREEN, BG, name));
  expect_row(0, "Cafe ");
  expect_accent(3, 0, 0x301);
  draw_dim(THEME_OVERLAY);
  expect_accent(3, 0, 0x301);
  TEST_ASSERT_EQUAL_HEX32(THEME_OVERLAY, terminal_foreground(3, 0));
  TEST_ASSERT_EQUAL_INT(1, draw_text(0, 1, 9, THEME_GREEN, BG, "\u0301a"));
  expect_row(1, "a ");
}

static void skips_invisible_characters(void)
{
  const char *name = "a\u200D\u202E\u202C\uFE0Fb\U0001F3FDc";

  draw_clear(BG);
  TEST_ASSERT_EQUAL_INT(3, draw_text_width(name));
  TEST_ASSERT_EQUAL_INT(3, draw_text(0, 0, 9, THEME_GREEN, BG, name));
  expect_row(0, "abc ");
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
  TEST_ASSERT_EQUAL_HEX32(THEME_DIM, terminal_foreground(0, 0));
}

static void draws_a_card_with_an_optional_title(void)
{
  draw_clear(BG);
  draw_card(0, 0, 12, 3, "CPU");
  draw_card(0, 4, 6, 3, NULL);
  expect_row(0, "\u256D\u2500 CPU \u2500\u2500\u2500\u2500\u256E");
  expect_row(4, "\u256D\u2500\u2500\u2500\u2500\u256E");
}

static void fills_progress_without_gaps(void)
{
  draw_clear(BG);
  draw_progress(0, 0, 4, 0.5, THEME_ACCENT, BG);
  draw_progress(0, 1, 4, 0.65, THEME_ACCENT, BG);
  expect_row(0, "\u2501\u2501\u2501\u2501");
  TEST_ASSERT_EQUAL_HEX32(0x2501, terminal_glyph(2, 1));
  TEST_ASSERT_EQUAL_HEX32(0x2501, terminal_glyph(3, 1));
  TEST_ASSERT_EQUAL_HEX32(THEME_ACCENT, terminal_foreground(1, 0));
  TEST_ASSERT_EQUAL_HEX32(THEME_TRACK, terminal_foreground(2, 0));
  TEST_ASSERT_EQUAL_HEX32(THEME_ACCENT, terminal_foreground(2, 1));
  TEST_ASSERT_EQUAL_HEX32(THEME_TRACK, terminal_foreground(3, 1));
  TEST_ASSERT_EQUAL_HEX32(BG, terminal_background(0, 0));
}

static void keeps_progress_inside_the_bar(void)
{
  draw_clear(BG);
  draw_progress(0, 0, 3, 7.0, THEME_ACCENT, BG);
  draw_progress(0, 1, 3, -1.0, THEME_ACCENT, BG);
  expect_row(0, "\u2501\u2501\u2501 ");
  TEST_ASSERT_EQUAL_HEX32(THEME_ACCENT, terminal_foreground(2, 0));
  TEST_ASSERT_EQUAL_HEX32(THEME_TRACK, terminal_foreground(0, 1));
}

static void shows_a_little_progress(void)
{
  draw_clear(BG);
  draw_progress(0, 0, 4, 0.01, THEME_ACCENT, BG);
  draw_progress(0, 1, 4, 0.009, THEME_ACCENT, BG);
  TEST_ASSERT_EQUAL_HEX32(THEME_ACCENT, terminal_foreground(0, 0));
  TEST_ASSERT_EQUAL_HEX32(THEME_TRACK, terminal_foreground(1, 0));
  TEST_ASSERT_EQUAL_HEX32(THEME_TRACK, terminal_foreground(0, 1));
}

static void keeps_the_track_visible_on_a_selected_row(void)
{
  draw_clear(BG);
  draw_progress(0, 0, 4, 0.5, THEME_ACCENT, THEME_SELECTED);
  TEST_ASSERT_EQUAL_HEX32(THEME_OVERLAY, terminal_foreground(3, 0));
  TEST_ASSERT_EQUAL_HEX32(THEME_SELECTED, terminal_background(3, 0));
}

static void draws_bars_with_gaps(void)
{
  const double values[4] = {0.0, 25.0, 50.0, 400.0};

  draw_clear(BG);
  draw_bars(0, 0, 2, values, 4, 100.0, THEME_BLUE_DARK, THEME_BLUE_LIGHT);
  expect_row(1, "\u2581 \u2584 \u2588 \u2588");
  TEST_ASSERT_EQUAL_HEX32(' ', terminal_glyph(4, 0));
  TEST_ASSERT_EQUAL_HEX32(0x2588, terminal_glyph(6, 0));
  TEST_ASSERT_EQUAL_HEX32(THEME_TRACK, terminal_foreground(0, 1));
}

static void brightens_bars_towards_the_top(void)
{
  const double values[1] = {3.0};

  draw_clear(BG);
  draw_bars(0, 0, 3, values, 1, 3.0, 0x000000, 0x204060);
  TEST_ASSERT_EQUAL_HEX32(0x000000, terminal_foreground(0, 2));
  TEST_ASSERT_EQUAL_HEX32(0x102030, terminal_foreground(0, 1));
  TEST_ASSERT_EQUAL_HEX32(0x204060, terminal_foreground(0, 0));
}

static void draws_bars_in_a_single_row(void)
{
  const double values[2] = {50.0, 100.0};

  draw_clear(BG);
  draw_bars(0, 0, 1, values, 2, 100.0, THEME_BLUE_DARK, THEME_BLUE_LIGHT);
  expect_row(0, "\u2584 \u2588");
  TEST_ASSERT_EQUAL_HEX32(THEME_BLUE_DARK, terminal_foreground(2, 0));
}

static void shows_the_smallest_value_as_a_bar(void)
{
  const double values[2] = {0.001, 0.0};

  draw_clear(BG);
  draw_bars(0, 0, 2, values, 2, 100.0, THEME_BLUE_DARK, THEME_BLUE_LIGHT);
  TEST_ASSERT_EQUAL_HEX32(0x2581, terminal_glyph(0, 1));
  TEST_ASSERT_EQUAL_HEX32(THEME_BLUE_DARK, terminal_foreground(0, 1));
  TEST_ASSERT_EQUAL_HEX32(THEME_TRACK, terminal_foreground(2, 1));
}

static void draws_flat_bars_without_a_maximum(void)
{
  const double values[2] = {1.0, 2.0};

  draw_clear(BG);
  draw_bars(0, 0, 2, values, 2, 0.0, THEME_BLUE_DARK, THEME_BLUE_LIGHT);
  expect_row(1, "\u2581 \u2581");
  TEST_ASSERT_EQUAL_HEX32(THEME_TRACK, terminal_foreground(2, 1));
}

static void draws_badges_and_key_hints(void)
{
  draw_clear(BG);
  TEST_ASSERT_EQUAL_INT(4, draw_badge(0, 0, "ok", THEME_GREEN, THEME_SURFACE));
  TEST_ASSERT_EQUAL_HEX32(THEME_SURFACE, terminal_background(0, 0));
  TEST_ASSERT_EQUAL_HEX32(THEME_SURFACE, terminal_background(3, 0));
  TEST_ASSERT_EQUAL_HEX32(BG, terminal_background(4, 0));
  TEST_ASSERT_EQUAL_INT(14, draw_key_hint(0, 1, "esc", "close"));
  TEST_ASSERT_EQUAL_INT(11, draw_key_hint_width("esc", "close"));
  expect_row(1, " esc  close");
}

static void draws_dots(void)
{
  draw_clear(BG);
  draw_dot(0, 0, THEME_RED, BG);
  expect_row(0, "\u25CF");
  TEST_ASSERT_EQUAL_HEX32(THEME_RED, terminal_foreground(0, 0));
}

static void moves_a_highlight_across_the_skeleton(void)
{
  draw_clear(BG);
  draw_skeleton(0, 0, 10, 0, BG);
  TEST_ASSERT_EQUAL_HEX32(THEME_SKELETON, terminal_foreground(0, 0));
  draw_skeleton(0, 0, 10, 8, BG);
  TEST_ASSERT_EQUAL_HEX32(THEME_SHIMMER, terminal_foreground(0, 0));
  TEST_ASSERT_EQUAL_HEX32(THEME_SHIMMER, terminal_foreground(8, 0));
  TEST_ASSERT_EQUAL_HEX32(THEME_SKELETON, terminal_foreground(9, 0));
}

static void dims_everything_but_keeps_the_text(void)
{
  draw_clear(BG);
  draw_text(0, 0, 10, THEME_RED, THEME_SURFACE, "text");
  draw_dim(THEME_OVERLAY);
  expect_row(0, "text");
  TEST_ASSERT_EQUAL_HEX32(THEME_OVERLAY, terminal_foreground(0, 0));
  TEST_ASSERT_EQUAL_HEX32(BG, terminal_background(0, 0));
}

static void presents_the_drawn_cells(void)
{
  struct tb_cell *cell = NULL;

  draw_clear(BG);
  draw_text(0, 0, 1, THEME_RED, BG, "x");
  draw_present();
  TEST_ASSERT_EQUAL_INT(TB_OK, tb_get_cell(0, 0, 0, &cell));
  TEST_ASSERT_EQUAL_INT('x', cell != NULL ? cell->ch : 0);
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

  TEST_ASSERT_EQUAL_HEX32(16, palette_color(0x000000));
  TEST_ASSERT_EQUAL_HEX32(196, palette_color(0xFF0000));
  TEST_ASSERT_EQUAL_HEX32(58, palette_color(0x5F5F00));
  TEST_ASSERT_EQUAL_HEX32(231, palette_color(0xFFFFFF));
  TEST_ASSERT_EQUAL_HEX32(244, palette_color(0x808080));
  TEST_ASSERT_EQUAL_HEX32(141, palette_color(THEME_ACCENT));
  TEST_ASSERT_EQUAL_HEX32(141U | TB_BOLD,
                          palette_color(THEME_ACCENT | DRAW_BOLD));
  TEST_ASSERT_EQUAL_HEX32(232, terminal_background(0, 0));

  tb_set_output_mode(TB_OUTPUT_TRUECOLOR);
  draw_set_truecolor(true);
}

int main(void)
{
  UNITY_BEGIN();
  terminal_open(40, 12);
  RUN_TEST(reports_the_terminal_size);
  RUN_TEST(clears_and_fills_with_a_background);
  RUN_TEST(writes_text_up_to_the_limit);
  RUN_TEST(replaces_control_characters);
  RUN_TEST(stops_at_text_cut_inside_a_character);
  RUN_TEST(gives_wide_characters_two_columns);
  RUN_TEST(clears_wide_characters_cut_in_half);
  RUN_TEST(keeps_accents_on_their_letter);
  RUN_TEST(skips_invisible_characters);
  RUN_TEST(clips_long_text_with_an_ellipsis);
  RUN_TEST(draws_a_box_with_round_corners);
  RUN_TEST(draws_a_card_with_an_optional_title);
  RUN_TEST(fills_progress_without_gaps);
  RUN_TEST(keeps_progress_inside_the_bar);
  RUN_TEST(shows_a_little_progress);
  RUN_TEST(keeps_the_track_visible_on_a_selected_row);
  RUN_TEST(draws_bars_with_gaps);
  RUN_TEST(brightens_bars_towards_the_top);
  RUN_TEST(draws_bars_in_a_single_row);
  RUN_TEST(shows_the_smallest_value_as_a_bar);
  RUN_TEST(draws_flat_bars_without_a_maximum);
  RUN_TEST(draws_badges_and_key_hints);
  RUN_TEST(draws_dots);
  RUN_TEST(moves_a_highlight_across_the_skeleton);
  RUN_TEST(dims_everything_but_keeps_the_text);
  RUN_TEST(presents_the_drawn_cells);
  RUN_TEST(picks_the_nearest_palette_color);
  terminal_close();
  return UNITY_END();
}
