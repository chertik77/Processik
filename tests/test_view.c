#include <stdbool.h>
#include <stdio.h>
#include <unity.h>

#include "support/assertions.h"
#include "support/terminal.h"
#include "ui/theme.h"
#include "ui/view.h"

#define WIDTH     100
#define HEIGHT    30
#define COUNT     8
#define FIRST_ROW 12
#define MEGABYTE  (1024ULL * 1024)

static Process items[COUNT];
static ProcessList processes = {items, COUNT};
static int visible[COUNT];

static void set_process(int index, const char *name, char state, double cpu)
{
  Process *process = &items[index];
  Process empty = {0};

  *process = empty;
  process->pid = (index + 1) * 100;
  process->state = state;
  process->has_usage = true;
  process->memory_bytes = (unsigned long long)(index + 1) * MEGABYTE;
  process->has_cpu_percent = true;
  process->cpu_percent = cpu;
  snprintf(process->name, sizeof(process->name), "%s", name);
}

static ViewState make_state(void)
{
  ViewState state = {0};

  set_process(0, "alpha", 'R', 90.0);
  set_process(1, "bravo", 'T', 50.0);
  set_process(2, "charlie", 'Z', 5.0);
  set_process(3, "delta", 'D', 0.0);
  set_process(4, "echo", 'I', 0.0);
  set_process(5, "foxtrot", '?', 0.0);
  set_process(6, "golf", 'S', 0.0);
  set_process(7, "hotel", 't', 0.0);
  items[7].has_usage = false;
  items[7].has_cpu_percent = false;

  for (int i = 0; i < COUNT; i++)
  {
    visible[i] = i;
  }

  state.processes = &processes;
  state.visible = visible;
  state.visible_count = COUNT;
  state.system.cpu_count = 8;
  state.system.memory_used_bytes = 6 * MEGABYTE;
  state.system.memory_total_bytes = 8 * MEGABYTE;
  state.cpu_percent = 90.0;
  return state;
}

static void expect_shown(const char *text)
{
  ASSERT_CONTAINS(text, terminal_text());
}

static void expect_hidden(const char *text)
{
  int x = 0;
  int y = 0;

  TEST_ASSERT_FALSE(terminal_find(text, &x, &y));
}

static void draw(ViewState *state, int width, int height)
{
  terminal_close();
  terminal_open(width, height);
  view_draw(state);
}

static void shows_the_header_and_cards(void)
{
  ViewState state = make_state();

  draw(&state, WIDTH, HEIGHT);
  expect_shown("processik  8 cores");
  expect_hidden("live");
  expect_shown("90.0%");
  expect_shown("all cores");
  expect_shown("6.0M");
  expect_shown("of 8.0M \u00B7 75% used");
  expect_shown("sorted by CPU");
  expect_shown("1 running");
  expect_shown("1 stopped");
}

static void draw_counts(int running, int stopped)
{
  static Process many[300];
  const ProcessList list = {many, running + stopped};
  ViewState state = make_state();

  for (int i = 0; i < list.count; i++)
  {
    many[i].state = i < running ? 'R' : 'T';
  }

  state.processes = &list;
  state.visible_count = 0;
  draw(&state, 80, HEIGHT);
}

static void keeps_the_counts_inside_the_card(void)
{
  draw_counts(9, 9);
  expect_shown("\u2502  9 running   9 stopped \u2502");
  TEST_ASSERT_EQUAL_HEX32(THEME_SURFACE, terminal_background(54, 6));
  draw_counts(11, 12);
  expect_shown("\u2502 11 running  12 stopped \u2502");
  TEST_ASSERT_EQUAL_HEX32(THEME_BACKGROUND, terminal_background(54, 6));
  draw_counts(150, 150);
  expect_shown("\u2502 150 running  150 stop\u2026 \u2502");
}

static void colors_the_cpu_bar_by_load(void)
{
  ViewState state = make_state();

  draw(&state, WIDTH, HEIGHT);
  TEST_ASSERT_EQUAL_HEX32(THEME_RED, terminal_foreground(4, 6));
  state.cpu_percent = 60.0;
  draw(&state, WIDTH, HEIGHT);
  TEST_ASSERT_EQUAL_HEX32(THEME_YELLOW, terminal_foreground(4, 6));
  state.cpu_percent = 10.0;
  draw(&state, WIDTH, HEIGHT);
  TEST_ASSERT_EQUAL_HEX32(THEME_ACCENT, terminal_foreground(4, 6));
}

static void handles_missing_system_numbers(void)
{
  ViewState state = make_state();

  state.cpu_percent = 0.0;
  state.system.memory_used_bytes = 0;
  state.system.memory_total_bytes = 0;
  draw(&state, WIDTH, HEIGHT);
  expect_shown("0.0%");
  expect_shown("of 0B \u00B7 0% used");
}

static void shows_a_skeleton_while_loading(void)
{
  ViewState state = make_state();

  state.loading = true;
  state.frame = 3;
  draw(&state, WIDTH, HEIGHT);
  expect_shown("\u2584\u2584\u2584");
  expect_hidden("alpha");
  expect_hidden("sorted by");
  expect_hidden("1 / 8");
}

static void shows_every_process_state(void)
{
  ViewState state = make_state();

  draw(&state, WIDTH, HEIGHT);
  expect_shown("alpha");
  expect_shown("\u25CF running");
  expect_shown("\u25CF stopped");
  expect_shown("\u25CF zombie");
  expect_shown("\u25CF waiting");
  expect_shown("\u25CF idle");
  expect_shown("\u25CF unknown");
  expect_shown("\u25CF sleeping");
  TEST_ASSERT_EQUAL_HEX32(THEME_GREEN, terminal_color_of("\u25CF running"));
  TEST_ASSERT_EQUAL_HEX32(THEME_YELLOW, terminal_color_of("\u25CF stopped"));
  TEST_ASSERT_EQUAL_HEX32(THEME_RED, terminal_color_of("\u25CF zombie"));
  TEST_ASSERT_EQUAL_HEX32(THEME_BLUE, terminal_color_of("\u25CF waiting"));
}

static void shows_usage_or_a_dash(void)
{
  ViewState state = make_state();

  draw(&state, WIDTH, HEIGHT);
  expect_shown(" 90.0%        1.0M");
  expect_shown(" 50.0%        2.0M");
  expect_shown("\u2014            \u2014");
}

static void marks_the_sorted_column(void)
{
  const SortKey keys[] = {SORT_CPU, SORT_MEMORY, SORT_PID, SORT_NAME};
  const char *titles[] = {
      "CPU \u2193",
      "\u2193 Memory",
      "\u2191 PID",
      "Name \u2191",
  };
  ViewState state = make_state();

  for (int i = 0; i < 4; i++)
  {
    state.sort_key = keys[i];
    draw(&state, WIDTH, HEIGHT);

    for (int j = 0; j < 4; j++)
    {
      if (i == j)
      {
        expect_shown(titles[j]);
      }
      else
      {
        expect_hidden(titles[j]);
      }
    }
  }
}

static void keeps_the_numbers_grey_in_every_sort(void)
{
  const SortKey keys[] = {SORT_CPU, SORT_MEMORY, SORT_PID, SORT_NAME};
  ViewState state = make_state();

  for (int i = 0; i < 4; i++)
  {
    state.sort_key = keys[i];
    draw(&state, WIDTH, HEIGHT);
    TEST_ASSERT_EQUAL_HEX32(THEME_SUBTLE, terminal_color_of("200"));
    TEST_ASSERT_EQUAL_HEX32(THEME_MUTED, terminal_color_of("50.0%"));
    TEST_ASSERT_EQUAL_HEX32(THEME_MUTED, terminal_color_of("2.0M"));
  }
}

static void offers_to_resume_a_paused_process(void)
{
  ViewState state = make_state();

  draw(&state, WIDTH, HEIGHT);
  expect_shown("p  pause");
  expect_hidden("p  resume");
  state.selected = 1;
  draw(&state, WIDTH, HEIGHT);
  expect_shown("p  resume");
  expect_hidden("p  pause");
  state.selected = 7;
  draw(&state, WIDTH, HEIGHT);
  expect_shown("p  pause");
}

static void offers_to_pause_while_loading(void)
{
  ViewState state = make_state();

  state.selected = 1;
  state.loading = true;
  draw(&state, WIDTH, HEIGHT);
  expect_shown("p  pause");
}

static void draws_thin_bars_in_the_table(void)
{
  ViewState state = make_state();

  draw(&state, WIDTH, HEIGHT);
  expect_shown(
      "\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501  90.0%");
  expect_shown(
      "\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501  50.0%");
}

static void ends_a_name_that_does_not_fit(void)
{
  ViewState state = make_state();

  set_process(0, "Chromium Helper (Aperitif Renderer)", 'R', 90.0);
  draw(&state, WIDTH, HEIGHT);
  expect_shown("Chromium Helper (Aperitif Renderer) ");
  draw(&state, 80, HEIGHT);
  expect_shown("Chromium Helper (A\u2026  \u25CF running");
  expect_shown("bravo ");
}

static void highlights_the_selected_row(void)
{
  ViewState state = make_state();

  state.selected = 1;
  draw(&state, WIDTH, HEIGHT);
  TEST_ASSERT_EQUAL_HEX32(THEME_BACKGROUND, terminal_background(4, FIRST_ROW));
  TEST_ASSERT_EQUAL_HEX32(THEME_SELECTED,
                          terminal_background(4, FIRST_ROW + 1));
  expect_shown("2 / 8");
}

static void scrolls_to_the_selected_row(void)
{
  ViewState state = make_state();

  state.selected = 6;
  draw(&state, WIDTH, 17);
  TEST_ASSERT_EQUAL_INT(4, state.scroll);
  expect_shown("golf");
  expect_hidden("alpha");
  state.selected = 2;
  draw(&state, WIDTH, 17);
  TEST_ASSERT_EQUAL_INT(2, state.scroll);
  expect_shown("charlie");
  expect_hidden("golf");
}

static void offers_only_useful_keys_without_results(void)
{
  ViewState state = make_state();

  state.visible_count = 0;
  snprintf(state.query, sizeof(state.query), "nothing");
  draw(&state, WIDTH, HEIGHT);
  expect_shown(" /  search    esc  clear    q  quit ");
  expect_hidden("details");
  expect_hidden("pause");
  expect_hidden("end");
  state.query[0] = '\0';
  draw(&state, WIDTH, HEIGHT);
  expect_hidden("clear");
  state.loading = true;
  draw(&state, WIDTH, HEIGHT);
  expect_shown("details");
}

static void moves_the_position_when_it_does_not_fit(void)
{
  ViewState state = make_state();
  int x = 0;
  int y = 0;

  draw(&state, WIDTH, HEIGHT);
  TEST_ASSERT_TRUE(terminal_find("1 / 8", &x, &y));
  TEST_ASSERT_EQUAL_INT(HEIGHT - 1, y);
  draw(&state, 80, HEIGHT);
  expect_shown("quit");
  expect_shown("\u2500 1 / 8 \u2500\u256F");
}

static void shows_notices_by_kind(void)
{
  ViewState state = make_state();

  snprintf(state.notice, sizeof(state.notice), "Paused alpha");
  draw(&state, WIDTH, HEIGHT);
  TEST_ASSERT_EQUAL_HEX32(THEME_GREEN,
                          terminal_color_of("\u25CF Paused alpha"));
  state.notice_is_error = true;
  draw(&state, WIDTH, HEIGHT);
  TEST_ASSERT_EQUAL_HEX32(THEME_RED, terminal_color_of("\u25CF Paused alpha"));
}

static void cuts_a_notice_that_is_too_long(void)
{
  ViewState state = make_state();

  snprintf(state.notice, sizeof(state.notice), "%0*d", 150, 0);
  draw(&state, 80, HEIGHT);
  expect_shown("8 cores   \u25CF 000");
  expect_shown("000\u2026   ");
}

static void ignores_a_notice_without_readable_text(void)
{
  ViewState state = make_state();

  snprintf(state.notice, sizeof(state.notice), "\xC3");
  draw(&state, WIDTH, HEIGHT);
  TEST_ASSERT_EQUAL_HEX32(' ', terminal_glyph(WIDTH - 5, 1));
}

static void shows_the_filter_above_the_table(void)
{
  ViewState state = make_state();

  snprintf(state.query, sizeof(state.query), "al");
  state.visible_count = 1;
  draw(&state, WIDTH, HEIGHT);
  expect_shown("/ al \u00B7 1 of 8");
  expect_shown("alpha");
  expect_hidden("bravo");
}

static void explains_an_empty_result(void)
{
  ViewState state = make_state();

  snprintf(state.query, sizeof(state.query), "nothing");
  state.visible_count = 0;
  draw(&state, WIDTH, HEIGHT);
  expect_shown("No processes match \"nothing\"");
  expect_hidden(" / 0");
}

static void shows_the_search_input(void)
{
  ViewState state = make_state();

  state.searching = true;
  draw(&state, WIDTH, HEIGHT);
  expect_shown("/ \u258F");
  expect_shown("Search by name, PID or status");
  expect_shown("8 matches");
  expect_shown("esc  clear");
  expect_hidden("quit");
}

static void blinks_the_search_caret(void)
{
  ViewState state = make_state();

  snprintf(state.query, sizeof(state.query), "al");
  state.searching = true;
  state.visible_count = 1;
  state.frame = 6;
  draw(&state, WIDTH, HEIGHT);
  expect_shown("/ al ");
  expect_shown("1 match ");
  expect_hidden("/ al\u258F");
  expect_hidden("Search by name, PID or status");
}

static void shows_the_sort_choices(void)
{
  ViewState state = make_state();

  state.sorting = true;
  draw(&state, 80, HEIGHT);
  expect_shown("Sort by");
  expect_shown("c  CPU");
  expect_shown("m  memory");
  expect_shown("n  name");
  expect_shown("i  PID");
  expect_shown("esc  cancel");
  expect_hidden("quit");
}

static void open_detail(ViewState *state, int selected)
{
  state->detail_open = true;
  state->selected = selected;
  snprintf(state->detail_user, sizeof(state->detail_user), "denys");
  snprintf(state->detail_command, sizeof(state->detail_command),
           "/usr/bin/alpha --serve");
}

static void shows_process_details_with_charts(void)
{
  ViewState state = make_state();

  history_push(&items[0].history, 25.0, 3 * MEGABYTE);
  history_push(&items[0].history, 75.0, 1 * MEGABYTE);
  history_push(&items[0].history, 50.0, 2 * MEGABYTE);
  items[0].thread_count = 4;
  open_detail(&state, 0);
  draw(&state, WIDTH, HEIGHT);
  expect_shown("PID 100 \u00B7 user denys \u00B7 4 threads");
  expect_shown("/usr/bin/alpha --serve");
  expect_shown("avg 50.0% \u00B7 peak 75.0%");
  expect_shown("50.0% ");
  expect_shown("low 1.0M \u00B7 peak 3.0M");
  expect_shown("3 min ago");
  expect_shown(" now ");
  expect_shown("75.0%  ");
  expect_shown("37.5%  ");
  expect_shown("3.0M  ");
  expect_shown("1.5M  ");
  expect_shown("esc  close");
  TEST_ASSERT_EQUAL_HEX32(THEME_OVERLAY, terminal_foreground(4, 1));
}

static void scales_the_chart_above_one_core(void)
{
  ViewState state = make_state();

  history_push(&items[0].history, 400.0, MEGABYTE);
  history_push(&items[0].history, 200.0, MEGABYTE);
  items[0].thread_count = 1;
  open_detail(&state, 0);
  draw(&state, WIDTH, HEIGHT);
  expect_shown("1 thread ");
  expect_shown("avg 300.0% \u00B7 peak 400.0%");
}

static void labels_a_quiet_chart_with_one_percent(void)
{
  ViewState state = make_state();

  history_push(&items[0].history, 0.2, MEGABYTE);
  open_detail(&state, 0);
  draw(&state, WIDTH, HEIGHT);
  expect_shown("peak 0.2%");
  expect_shown(" 1.0%  ");
  expect_shown(" 0.5%  ");
}

static int tallest_bar(void)
{
  for (int x = WIDTH - 1; x >= 0; x--)
  {
    if (terminal_glyph(x, 11) == 0x2588)
    {
      return x;
    }
  }

  return -1;
}

static void moves_bars_only_when_one_is_full(void)
{
  ViewState state = make_state();
  const int newest = 82;

  open_detail(&state, 0);

  for (int i = 0; i < (HISTORY_SIZE * 2) + 1; i++)
  {
    history_push(&items[0].history, 1.0, MEGABYTE);
  }

  for (int i = 0; i < 3; i++)
  {
    history_push(&items[0].history, 90.0, MEGABYTE);
    draw(&state, WIDTH, HEIGHT);
    TEST_ASSERT_EQUAL_INT(newest, tallest_bar());
  }

  for (int i = 0; i < HISTORY_SIZE - 4; i++)
  {
    history_push(&items[0].history, 1.0, MEGABYTE);
    draw(&state, WIDTH, HEIGHT);
    TEST_ASSERT_EQUAL_INT(newest - 2 - (i / 4 * 2), tallest_bar());
  }

  for (int i = 0; i < 4; i++)
  {
    history_push(&items[0].history, 1.0, MEGABYTE);
  }

  draw(&state, WIDTH, HEIGHT);
  expect_shown("peak 1.0%");
}

static void fits_the_details_in_a_small_window(void)
{
  ViewState state = make_state();

  history_push(&items[0].history, 50.0, MEGABYTE);
  open_detail(&state, 0);
  draw(&state, 80, 17);
  expect_shown("avg 50.0%");
  expect_shown("50.0%  ");
  expect_hidden("25.0%  ");
  expect_shown("3 min ago");
  expect_shown("esc  close");
  TEST_ASSERT_EQUAL_HEX32(0x256D, terminal_glyph(3, 0));
  TEST_ASSERT_EQUAL_HEX32(0x256F, terminal_glyph(75, 16));
}

static void shows_cpu_use_above_ten_cores(void)
{
  ViewState state = make_state();

  items[0].cpu_percent = 1600.0;
  history_push(&items[0].history, 1600.0, MEGABYTE);
  draw(&state, WIDTH, HEIGHT);
  expect_shown("\u2501  1600%  ");
  expect_shown("\u2501  50.0%  ");
  open_detail(&state, 0);
  draw(&state, WIDTH, HEIGHT);
  expect_shown("avg 1600% \u00B7 peak 1600%");
  expect_shown("\u2502   1600%  ");
}

static void explains_missing_history(void)
{
  ViewState state = make_state();

  open_detail(&state, 0);
  draw(&state, WIDTH, HEIGHT);
  expect_shown("Collecting the first samples...");
  expect_hidden("sudo");
  expect_hidden("thread");
  open_detail(&state, 7);
  draw(&state, WIDTH, HEIGHT);
  expect_shown("No usage data for this process.");
  expect_shown("Run with sudo");
  TEST_ASSERT_EQUAL_HEX32(0x256D, terminal_glyph(13, 10));
  TEST_ASSERT_EQUAL_HEX32(0x256F, terminal_glyph(85, 19));
  items[7].state = 'Z';
  draw(&state, WIDTH, HEIGHT);
  expect_shown("It has exited");
  expect_hidden("sudo");
}

static void skips_details_without_a_selection(void)
{
  ViewState state = make_state();

  open_detail(&state, 0);
  state.visible_count = 0;
  draw(&state, WIDTH, HEIGHT);
  expect_hidden("esc  close");
}

static void asks_for_confirmation(void)
{
  ViewState state = make_state();
  ViewDialog dialog = {
      .open = true,
      .title = "Terminate this process?",
      .name = "alpha",
      .message = " (PID 100) will receive SIGTERM.",
      .detail = "It gets a chance to save its work and exit.",
      .confirm = "Terminate",
  };

  state.dialog = dialog;
  draw(&state, WIDTH, HEIGHT);
  expect_shown(dialog.title);
  expect_shown("  alpha (PID 100) will receive SIGTERM.  ");
  expect_shown(dialog.detail);
  expect_shown(" n Cancel ");
  expect_shown(" y Terminate ");
  snprintf(state.dialog.name, sizeof(state.dialog.name), "%0*d", 60, 0);
  draw(&state, WIDTH, HEIGHT);
  expect_shown("000\u2026 (PID 100) will receive SIGTERM.  \u2502");
  TEST_ASSERT_EQUAL_HEX32(THEME_OVERLAY, terminal_foreground(4, 1));
}

static void asks_for_a_larger_terminal(void)
{
  ViewState state = make_state();

  draw(&state, 60, HEIGHT);
  expect_shown("Enlarge the terminal to 80\u00D717");
  expect_hidden("processik");
  draw(&state, WIDTH, 10);
  expect_shown("Enlarge the terminal to 80\u00D717");
  draw(&state, 10, 5);
  expect_shown("Enlarge th");
}

int main(void)
{
  UNITY_BEGIN();
  terminal_open(WIDTH, HEIGHT);
  RUN_TEST(shows_the_header_and_cards);
  RUN_TEST(keeps_the_counts_inside_the_card);
  RUN_TEST(colors_the_cpu_bar_by_load);
  RUN_TEST(handles_missing_system_numbers);
  RUN_TEST(shows_a_skeleton_while_loading);
  RUN_TEST(shows_every_process_state);
  RUN_TEST(shows_usage_or_a_dash);
  RUN_TEST(marks_the_sorted_column);
  RUN_TEST(keeps_the_numbers_grey_in_every_sort);
  RUN_TEST(offers_to_resume_a_paused_process);
  RUN_TEST(offers_to_pause_while_loading);
  RUN_TEST(draws_thin_bars_in_the_table);
  RUN_TEST(ends_a_name_that_does_not_fit);
  RUN_TEST(highlights_the_selected_row);
  RUN_TEST(scrolls_to_the_selected_row);
  RUN_TEST(offers_only_useful_keys_without_results);
  RUN_TEST(moves_the_position_when_it_does_not_fit);
  RUN_TEST(shows_notices_by_kind);
  RUN_TEST(cuts_a_notice_that_is_too_long);
  RUN_TEST(ignores_a_notice_without_readable_text);
  RUN_TEST(shows_the_filter_above_the_table);
  RUN_TEST(explains_an_empty_result);
  RUN_TEST(shows_the_search_input);
  RUN_TEST(blinks_the_search_caret);
  RUN_TEST(shows_the_sort_choices);
  RUN_TEST(shows_process_details_with_charts);
  RUN_TEST(scales_the_chart_above_one_core);
  RUN_TEST(labels_a_quiet_chart_with_one_percent);
  RUN_TEST(moves_bars_only_when_one_is_full);
  RUN_TEST(fits_the_details_in_a_small_window);
  RUN_TEST(shows_cpu_use_above_ten_cores);
  RUN_TEST(explains_missing_history);
  RUN_TEST(skips_details_without_a_selection);
  RUN_TEST(asks_for_confirmation);
  RUN_TEST(asks_for_a_larger_terminal);
  terminal_close();
  return UNITY_END();
}
