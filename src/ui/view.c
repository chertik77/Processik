#include "ui/view.h"

#include <stdio.h>
#include <string.h>

#include "format.h"
#include "ui/draw.h"
#include "ui/theme.h"

#define MIN_WIDTH   80
#define MIN_HEIGHT  17
#define CARDS_Y     3
#define CARD_HEIGHT 5
#define TABLE_Y     (CARDS_Y + CARD_HEIGHT + 1)
#define CPU_BAR     10
#define BAR_SAMPLES 4
#define CHART_BARS  (HISTORY_SIZE / BAR_SAMPLES)
#define CHART_X     8
#define CHART_WIDTH ((CHART_BARS * 2) - 1)

typedef struct Section
{
  const char *label;
  char value[24];
  char summary[64];
  char top[16];
  char middle[16];
  double bars[CHART_BARS];
  double max;
  uint32_t dark;
  uint32_t light;
} Section;

typedef struct Columns
{
  int pid;
  int name;
  int status;
  int cpu;
  int memory;
  int right;
} Columns;

static uint32_t level_color(double percent)
{
  if (percent >= 75.0)
  {
    return THEME_RED;
  }

  if (percent >= 40.0)
  {
    return THEME_YELLOW;
  }

  return THEME_ACCENT;
}

static int count_state(const ProcessList *list, char state)
{
  int count = 0;

  for (int i = 0; i < list->count; i++)
  {
    if (list->items[i].state == state)
    {
      count++;
    }
  }

  return count;
}

static void draw_header(const ViewState *state, int width)
{
  draw_text(2, 1, 1, THEME_ACCENT, THEME_BACKGROUND, "\u25C6");
  draw_text(4, 1, 16, THEME_FOREGROUND | DRAW_BOLD, THEME_BACKGROUND,
            "processik");

  char cores[32];

  snprintf(cores, sizeof(cores), "%d cores", state->system.cpu_count);
  draw_text(15, 1, 16, THEME_DIM, THEME_BACKGROUND, cores);

  if (state->notice[0] == '\0')
  {
    return;
  }

  int left = 15 + draw_text_width(cores) + 5;
  int right = width - 3;
  int notice_width = draw_text_width(state->notice);

  if (notice_width > right - left)
  {
    notice_width = right - left;
  }

  if (notice_width <= 0)
  {
    return;
  }

  uint32_t color = state->notice_is_error ? THEME_RED : THEME_GREEN;
  int notice_x = right - notice_width;

  draw_dot(notice_x - 2, 1, color, THEME_BACKGROUND);
  draw_text_clipped(notice_x, 1, notice_width, THEME_MUTED, THEME_BACKGROUND,
                    state->notice);
}

static void draw_cpu_card(const ViewState *state, int x, int width)
{
  int inner = width - 4;
  int y = CARDS_Y;

  draw_card(x, y, width, CARD_HEIGHT, "CPU");

  if (state->loading)
  {
    draw_skeleton(x + 2, y + 1, 8, state->frame, THEME_BACKGROUND);
    draw_skeleton(x + 2, y + 3, inner, state->frame, THEME_BACKGROUND);
    return;
  }

  double cpu = state->cpu_percent;
  char value[16];

  snprintf(value, sizeof(value), "%.1f%%", cpu);
  draw_text(x + 2, y + 1, inner, THEME_FOREGROUND | DRAW_BOLD, THEME_BACKGROUND,
            value);
  draw_text(x + 2, y + 2, inner, THEME_SUBTLE, THEME_BACKGROUND, "all cores");

  draw_progress(x + 2, y + 3, inner, cpu / 100.0, level_color(cpu),
                THEME_BACKGROUND);
}

static void draw_memory_card(const ViewState *state, int x, int width)
{
  int inner = width - 4;
  int y = CARDS_Y;

  draw_card(x, y, width, CARD_HEIGHT, "Memory");

  if (state->loading)
  {
    draw_skeleton(x + 2, y + 1, 12, state->frame, THEME_BACKGROUND);
    draw_skeleton(x + 2, y + 3, inner, state->frame, THEME_BACKGROUND);
    return;
  }

  unsigned long long used = state->system.memory_used_bytes;
  unsigned long long total = state->system.memory_total_bytes;
  double percent = total > 0 ? 100.0 * (double)used / (double)total : 0.0;
  char used_text[16];
  char total_text[16];
  char detail[48];

  format_bytes(used, used_text, sizeof(used_text));
  format_bytes(total, total_text, sizeof(total_text));
  snprintf(detail, sizeof(detail), "of %s \u00B7 %.0f%% used", total_text,
           percent);

  draw_text(x + 2, y + 1, inner, THEME_FOREGROUND | DRAW_BOLD, THEME_BACKGROUND,
            used_text);
  draw_text(x + 2, y + 2, inner, THEME_SUBTLE, THEME_BACKGROUND, detail);
  draw_progress(x + 2, y + 3, inner, percent / 100.0, level_color(percent),
                THEME_BACKGROUND);
}

static void draw_tasks_card(const ViewState *state, int x, int width)
{
  int inner = width - 4;
  int y = CARDS_Y;

  draw_card(x, y, width, CARD_HEIGHT, "Processes");

  if (state->loading)
  {
    draw_skeleton(x + 2, y + 1, 6, state->frame, THEME_BACKGROUND);
    draw_skeleton(x + 2, y + 3, inner / 2, state->frame, THEME_BACKGROUND);
    return;
  }

  const ProcessList *list = state->processes;
  char value[16];
  char sorted[32];

  snprintf(value, sizeof(value), "%d", list->count);
  snprintf(sorted, sizeof(sorted), "sorted by %s",
           sort_key_label(state->sort_key));
  draw_text(x + 2, y + 1, inner, THEME_FOREGROUND | DRAW_BOLD, THEME_BACKGROUND,
            value);
  draw_text(x + 2, y + 2, inner, THEME_SUBTLE, THEME_BACKGROUND, sorted);

  char running[32];
  char stopped[32];

  snprintf(running, sizeof(running), "%d running", count_state(list, 'R'));
  snprintf(stopped, sizeof(stopped), "%d stopped", count_state(list, 'T'));

  int text_width = draw_text_width(running) + draw_text_width(stopped);
  int next_x = x + 2;

  if (text_width + 4 <= inner)
  {
    next_x += draw_badge(next_x, y + 3, running, THEME_GREEN, THEME_SURFACE);
    draw_badge(next_x + 1, y + 3, stopped, THEME_YELLOW, THEME_SURFACE);
    return;
  }

  next_x +=
      draw_text(next_x, y + 3, inner, THEME_GREEN, THEME_BACKGROUND, running);
  next_x += 2;
  draw_text_clipped(next_x, y + 3, x + width - 2 - next_x, THEME_YELLOW,
                    THEME_BACKGROUND, stopped);
}

static Columns table_columns(int width)
{
  Columns columns;

  columns.right = width - 4;
  columns.pid = 4;
  columns.name = 13;
  columns.memory = columns.right - 8;
  columns.cpu = columns.memory - 4 - (CPU_BAR + 7);
  columns.status = columns.cpu - 13;
  return columns;
}

static void draw_column_title(int x, int y, const char *title,
                              const char *arrow)
{
  uint32_t color = arrow != NULL ? THEME_FOREGROUND : THEME_SUBTLE;
  int written = draw_text(x, y, 16, color, THEME_BACKGROUND, title);

  if (arrow != NULL)
  {
    draw_text(x + written + 1, y, 1, THEME_ACCENT, THEME_BACKGROUND, arrow);
  }
}

static void draw_number_title(int right, int y, const char *title,
                              const char *arrow)
{
  uint32_t color = arrow != NULL ? THEME_FOREGROUND : THEME_SUBTLE;
  int x = right - draw_text_width(title);

  draw_text(x, y, 16, color, THEME_BACKGROUND, title);

  if (arrow != NULL)
  {
    draw_text(x - 2, y, 1, THEME_ACCENT, THEME_BACKGROUND, arrow);
  }
}

static void draw_table_header(const ViewState *state, const Columns *columns,
                              int y)
{
  SortKey key = state->sort_key;
  const char *arrow = sort_key_ascends(key) ? "\u2191" : "\u2193";

  draw_number_title(columns->pid + 7, y, "PID", key == SORT_PID ? arrow : NULL);
  draw_column_title(columns->name, y, "Name", key == SORT_NAME ? arrow : NULL);
  draw_column_title(columns->status, y, "Status", NULL);
  draw_column_title(columns->cpu, y, "CPU", key == SORT_CPU ? arrow : NULL);
  draw_number_title(columns->memory + 8, y, "Memory",
                    key == SORT_MEMORY ? arrow : NULL);
}

static void draw_status(int x, int y, char state, uint32_t background)
{
  uint32_t color = THEME_DIM;

  if (state == 'R')
  {
    color = THEME_GREEN;
  }
  else if (state == 'T' || state == 't')
  {
    color = THEME_YELLOW;
  }
  else if (state == 'Z')
  {
    color = THEME_RED;
  }
  else if (state == 'D')
  {
    color = THEME_BLUE;
  }

  draw_dot(x, y, color, background);
  draw_text(x + 2, y, 10, THEME_MUTED, background, process_state_label(state));
}

static void draw_row(const Process *process, const Columns *columns, int y,
                     bool selected)
{
  uint32_t background = selected ? THEME_SELECTED : THEME_BACKGROUND;
  char text[32];

  draw_fill(3, y, columns->right - 2, 1, background);

  if (selected)
  {
    draw_text(3, y, 1, THEME_ACCENT, background, "\u258E");
  }

  snprintf(text, sizeof(text), "%7d", process->pid);
  draw_text(columns->pid, y, 7, THEME_SUBTLE, background, text);
  draw_text_clipped(columns->name, y, columns->status - columns->name - 2,
                    THEME_FOREGROUND, background, process->name);
  draw_status(columns->status, y, process->state, background);

  if (process->has_cpu_percent)
  {
    double cpu = process->cpu_percent;

    draw_progress(columns->cpu, y, CPU_BAR, cpu / 100.0, level_color(cpu),
                  background);

    char percent[16];

    format_percent(cpu, percent, sizeof(percent));
    snprintf(text, sizeof(text), "%6s", percent);
    draw_text(columns->cpu + CPU_BAR + 1, y, 6, THEME_MUTED, background, text);
  }
  else
  {
    draw_text(columns->cpu + CPU_BAR + 5, y, 1, THEME_DIM, background,
              "\u2014");
  }

  if (process->has_usage)
  {
    char memory[16];

    format_bytes(process->memory_bytes, memory, sizeof(memory));
    snprintf(text, sizeof(text), "%8s", memory);
    draw_text(columns->memory, y, 8, THEME_MUTED, background, text);
  }
  else
  {
    draw_text(columns->memory + 7, y, 1, THEME_DIM, background, "\u2014");
  }
}

static int table_rows(int height)
{
  return height - TABLE_Y - 5;
}

static void draw_table(ViewState *state, int width, int height)
{
  int table_height = height - TABLE_Y - 1;
  int rows = table_rows(height);
  Columns columns = table_columns(width);

  char title[SEARCH_QUERY_SIZE + 48];
  bool filtered = state->query[0] != '\0';

  if (filtered)
  {
    snprintf(title, sizeof(title), "/ %s \u00B7 %d of %d", state->query,
             state->visible_count, state->processes->count);
  }

  draw_card(2, TABLE_Y, width - 4, table_height, filtered ? title : NULL);
  draw_table_header(state, &columns, TABLE_Y + 1);
  draw_hline(3, TABLE_Y + 2, width - 6, THEME_BORDER, THEME_BACKGROUND);

  if (state->loading)
  {
    for (int row = 0; row < rows; row++)
    {
      int y = TABLE_Y + 3 + row;

      draw_skeleton(columns.pid + 2, y, 5, state->frame - row,
                    THEME_BACKGROUND);
      draw_skeleton(columns.name, y, 10 + ((row * 7) % 14), state->frame - row,
                    THEME_BACKGROUND);
      draw_skeleton(columns.cpu, y, CPU_BAR + 7, state->frame - row,
                    THEME_BACKGROUND);
    }

    return;
  }

  const ProcessList *list = state->processes;

  if (state->visible_count == 0 && filtered)
  {
    char message[SEARCH_QUERY_SIZE + 32];

    snprintf(message, sizeof(message), "No processes match \"%s\"",
             state->query);

    int message_x = (width - draw_text_width(message)) / 2;

    draw_text(message_x, TABLE_Y + 3 + (rows / 2), width - 8, THEME_MUTED,
              THEME_BACKGROUND, message);
    return;
  }

  if (state->selected < state->scroll)
  {
    state->scroll = state->selected;
  }

  if (state->selected >= state->scroll + rows)
  {
    state->scroll = state->selected - rows + 1;
  }

  for (int row = 0; row < rows; row++)
  {
    int index = state->scroll + row;

    if (index >= state->visible_count)
    {
      break;
    }

    draw_row(&list->items[state->visible[index]], &columns, TABLE_Y + 3 + row,
             index == state->selected);
  }
}

static void draw_search_input(const ViewState *state, int width, int height)
{
  int y = height - 1;
  int text_x = 4;

  draw_text(2, y, 1, THEME_ACCENT | DRAW_BOLD, THEME_BACKGROUND, "/");

  int written = draw_text(text_x, y, SEARCH_QUERY_SIZE, THEME_FOREGROUND,
                          THEME_BACKGROUND, state->query);
  int cursor_x = text_x + written;

  if ((state->frame / 6) % 2 == 0)
  {
    draw_text(cursor_x, y, 1, THEME_ACCENT, THEME_BACKGROUND, "\u258F");
  }

  if (state->query[0] == '\0')
  {
    draw_text(cursor_x + 1, y, 32, THEME_DIM, THEME_BACKGROUND,
              "Search by name, PID or status");
  }

  char matches[32];

  snprintf(matches, sizeof(matches), "%d %s", state->visible_count,
           state->visible_count == 1 ? "match" : "matches");

  int clear_x = width - 3 - draw_key_hint_width("esc", "clear");
  int apply_x = clear_x - 3 - draw_key_hint_width("\u21B5", "apply");
  int matches_x = apply_x - 3 - draw_text_width(matches);

  draw_text(matches_x, y, 32, THEME_SUBTLE, THEME_BACKGROUND, matches);
  draw_key_hint(apply_x, y, "\u21B5", "apply");
  draw_key_hint(clear_x, y, "esc", "clear");
}

static void draw_sort_choices(int width, int y)
{
  int x = 2;
  int cancel_x = width - 3 - draw_key_hint_width("esc", "cancel");

  x += draw_text(x, y, 16, THEME_FOREGROUND, THEME_BACKGROUND, "Sort by") + 3;
  x += draw_key_hint(x, y, "c", "CPU");
  x += draw_key_hint(x, y, "m", "memory");
  x += draw_key_hint(x, y, "n", "name");
  draw_key_hint(x, y, "i", "PID");
  draw_key_hint(cancel_x, y, "esc", "cancel");
}

static bool can_resume(const ViewState *state)
{
  if (state->loading || state->selected < 0 ||
      state->selected >= state->visible_count)
  {
    return false;
  }

  int index = state->visible[state->selected];

  return process_is_paused(&state->processes->items[index]);
}

static void draw_empty_footer(const ViewState *state, int y)
{
  int x = 2;

  x += draw_key_hint(x, y, "/", "search");

  if (state->query[0] != '\0')
  {
    x += draw_key_hint(x, y, "esc", "clear");
  }

  draw_key_hint(x, y, "q", "quit");
}

static void draw_footer(const ViewState *state, int width, int height)
{
  int y = height - 1;
  int x = 2;

  if (state->searching)
  {
    draw_search_input(state, width, height);
    return;
  }

  if (state->sorting)
  {
    draw_sort_choices(width, y);
    return;
  }

  if (!state->loading && state->visible_count == 0)
  {
    draw_empty_footer(state, y);
    return;
  }

  x += draw_key_hint(x, y, "\u21B5", "details");
  x += draw_key_hint(x, y, "/", "search");
  x += draw_key_hint(x, y, "s", "sort");
  x += draw_key_hint(x, y, "p", can_resume(state) ? "resume" : "pause");
  x += draw_key_hint(x, y, "x/X", "end");
  x += draw_key_hint(x, y, "q", "quit");

  if (state->loading)
  {
    return;
  }

  char position[32];

  snprintf(position, sizeof(position), "%d / %d", state->selected + 1,
           state->visible_count);

  int position_width = draw_text_width(position);
  int position_x = width - 3 - position_width;

  if (position_x >= x)
  {
    draw_text(position_x, y, 32, THEME_DIM, THEME_BACKGROUND, position);
    return;
  }

  draw_badge(width - 6 - position_width, y - 1, position, THEME_DIM,
             THEME_BACKGROUND);
}

static void add_to_bar(Section *section, const History *history, int position,
                       double value)
{
  int newest = (history->start + history->count - 1) / BAR_SAMPLES;
  int age = newest - ((history->start + position) / BAR_SAMPLES);
  int bar = CHART_BARS - 1 - age;

  if (bar >= 0 && value > section->bars[bar])
  {
    section->bars[bar] = value;
  }
}

static void build_cpu_section(const History *history, Section *section)
{
  double total = 0.0;
  double peak = 0.0;
  double latest = 0.0;

  section->label = "CPU";
  section->dark = THEME_VIOLET_DARK;
  section->light = THEME_VIOLET_LIGHT;

  for (int i = 0; i < history->count; i++)
  {
    double value = history->cpu_percent[history_slot(history, i)];

    add_to_bar(section, history, i, value);
    total += value;
    peak = value > peak ? value : peak;
    latest = value;
  }

  section->max = peak > 1.0 ? peak : 1.0;
  format_percent(section->max, section->top, sizeof(section->top));
  format_percent(section->max / 2, section->middle, sizeof(section->middle));
  format_percent(latest, section->value, sizeof(section->value));

  char average_text[16];
  char peak_text[16];

  format_percent(total / history->count, average_text, sizeof(average_text));
  format_percent(peak, peak_text, sizeof(peak_text));
  snprintf(section->summary, sizeof(section->summary), "avg %s \u00B7 peak %s",
           average_text, peak_text);
}

static void build_memory_section(const History *history, Section *section)
{
  unsigned long long low = 0;
  unsigned long long peak = 0;
  unsigned long long latest = 0;

  section->label = "Memory";
  section->dark = THEME_BLUE_DARK;
  section->light = THEME_BLUE_LIGHT;

  for (int i = 0; i < history->count; i++)
  {
    unsigned long long value = history->memory_bytes[history_slot(history, i)];

    add_to_bar(section, history, i, (double)value);
    low = i == 0 || value < low ? value : low;
    peak = value > peak ? value : peak;
    latest = value;
  }

  char low_text[16];
  char peak_text[16];

  section->max = (double)peak;
  format_bytes(latest, section->value, sizeof(section->value));
  format_bytes(low, low_text, sizeof(low_text));
  format_bytes(peak, peak_text, sizeof(peak_text));
  format_bytes(peak, section->top, sizeof(section->top));
  format_bytes(peak / 2, section->middle, sizeof(section->middle));
  snprintf(section->summary, sizeof(section->summary), "low %s \u00B7 peak %s",
           low_text, peak_text);
}

static void draw_axis_label(int x, int y, const char *text)
{
  int label_x = x + CHART_X - 2 - draw_text_width(text);

  draw_text(label_x, y, CHART_X, THEME_DIM, THEME_BACKGROUND, text);
}

static void draw_section(const Section *section, int x, int y, int width,
                         int rows)
{
  int label_width =
      draw_text(x, y, width, THEME_MUTED, THEME_BACKGROUND, section->label);
  int value_width = draw_text_width(section->value);
  int summary_x = x + label_width + 2;

  draw_text_clipped(summary_x, y, x + width - value_width - 2 - summary_x,
                    THEME_SUBTLE, THEME_BACKGROUND, section->summary);
  draw_text(x + width - value_width, y, 24, THEME_FOREGROUND | DRAW_BOLD,
            THEME_BACKGROUND, section->value);
  draw_axis_label(x, y + 1, section->top);

  if (rows % 2 == 0)
  {
    draw_axis_label(x, y + 1 + (rows / 2), section->middle);
  }

  draw_bars(x + CHART_X, y + 1, rows, section->bars, CHART_BARS, section->max,
            section->dark, section->light);
}

static void draw_detail(const ViewState *state, int width, int height)
{
  const ProcessList *list = state->processes;

  if (state->selected < 0 || state->selected >= state->visible_count)
  {
    return;
  }

  const Process *process = &list->items[state->visible[state->selected]];
  const History *history = &process->history;
  bool roomy = height >= 20;
  int rows = roomy ? 4 : 3;
  int panel_width = CHART_X + CHART_WIDTH + 6;
  int panel_height = roomy ? 20 : 17;

  if (history->count == 0 && !process->has_usage)
  {
    panel_height = 10;
  }

  int x = (width - panel_width) / 2;
  int y = (height - panel_height) / 2;
  int inner = panel_width - 6;
  int left = x + 3;
  char subtitle[96];

  snprintf(subtitle, sizeof(subtitle), "PID %d \u00B7 user %s", process->pid,
           state->detail_user);

  if (process->thread_count > 0)
  {
    size_t used = strlen(subtitle);

    snprintf(subtitle + used, sizeof(subtitle) - used, " \u00B7 %d %s",
             process->thread_count,
             process->thread_count == 1 ? "thread" : "threads");
  }

  draw_dim(THEME_OVERLAY);
  draw_box(x, y, panel_width, panel_height, THEME_DIM);
  draw_text_clipped(left, y + 1, inner - 12, THEME_FOREGROUND | DRAW_BOLD,
                    THEME_BACKGROUND, process->name);
  draw_status(x + panel_width - 13, y + 1, process->state, THEME_BACKGROUND);
  draw_text_clipped(left, y + 2, inner, THEME_SUBTLE, THEME_BACKGROUND,
                    subtitle);
  draw_text_clipped(left, y + 3, inner, THEME_MUTED, THEME_BACKGROUND,
                    state->detail_command);
  int footer_y = y + panel_height - 2;
  int hint_width = draw_key_hint_width("esc", "close");

  draw_key_hint(left + inner - hint_width, footer_y, "esc", "close");

  if (history->count == 0)
  {
    const char *message = process->has_usage
                              ? "Collecting the first samples..."
                              : "No usage data for this process.";

    draw_text(left, y + 5, inner, THEME_MUTED, THEME_BACKGROUND, message);

    if (!process->has_usage)
    {
      const char *reason =
          process->state == 'Z'
              ? "It has exited, but its parent hasn't noticed yet."
              : "Run with sudo to see processes of other users.";

      draw_text(left, y + 6, inner, THEME_SUBTLE, THEME_BACKGROUND, reason);
    }

    return;
  }

  Section cpu = {0};
  Section memory = {0};
  char oldest[16];
  int memory_y = y + 7 + rows;
  int axis_y = memory_y + 1 + rows;

  snprintf(oldest, sizeof(oldest), "%d min ago",
           HISTORY_SIZE * HISTORY_INTERVAL_MS / 60000);
  build_cpu_section(history, &cpu);
  build_memory_section(history, &memory);
  draw_section(&cpu, left, y + 5, inner, rows);
  draw_section(&memory, left, memory_y, inner, rows);
  draw_text(left + CHART_X, axis_y, 16, THEME_DIM, THEME_BACKGROUND, oldest);
  draw_text(left + inner - 3, axis_y, 3, THEME_DIM, THEME_BACKGROUND, "now");
}

static void draw_dialog(const ViewDialog *dialog, int width, int height)
{
  int dialog_width = 58;
  int dialog_height = 9;
  int x = (width - dialog_width) / 2;
  int y = (height - dialog_height) / 2;
  int inner = dialog_width - 6;

  draw_box(x, y, dialog_width, dialog_height, THEME_DIM);
  draw_text(x + 3, y + 2, inner, THEME_FOREGROUND | DRAW_BOLD, THEME_BACKGROUND,
            dialog->title);

  int message_width = draw_text_width(dialog->message);
  int name_width =
      draw_text_clipped(x + 3, y + 4, inner - message_width, THEME_MUTED,
                        THEME_BACKGROUND, dialog->name);

  draw_text(x + 3 + name_width, y + 4, message_width, THEME_MUTED,
            THEME_BACKGROUND, dialog->message);
  draw_text(x + 3, y + 5, inner, THEME_SUBTLE, THEME_BACKGROUND,
            dialog->detail);

  char confirm[32];

  snprintf(confirm, sizeof(confirm), "y %s", dialog->confirm);

  const char *cancel = "n Cancel";
  int confirm_x = x + dialog_width - 3 - (draw_text_width(confirm) + 2);
  int cancel_x = confirm_x - 2 - (draw_text_width(cancel) + 2);

  draw_badge(cancel_x, y + 7, cancel, THEME_FOREGROUND, THEME_SURFACE);
  draw_badge(confirm_x, y + 7, confirm, THEME_BACKGROUND | DRAW_BOLD,
             THEME_RED);
}

static void draw_too_small(int width, int height)
{
  char message[64];

  snprintf(message, sizeof(message), "Enlarge the terminal to %d\u00D7%d",
           MIN_WIDTH, MIN_HEIGHT);

  int x = (width - draw_text_width(message)) / 2;

  draw_text(x > 0 ? x : 0, height / 2, width, THEME_MUTED, THEME_BACKGROUND,
            message);
}

void view_draw(ViewState *state)
{
  int width = draw_width();
  int height = draw_height();

  draw_clear(THEME_BACKGROUND);

  if (width < MIN_WIDTH || height < MIN_HEIGHT)
  {
    draw_too_small(width, height);
    draw_present();
    return;
  }

  int card_width = (width - 6) / 3;
  int memory_x = 3 + card_width;
  int tasks_x = 4 + (2 * card_width);

  draw_header(state, width);
  draw_cpu_card(state, 2, card_width);
  draw_memory_card(state, memory_x, card_width);
  draw_tasks_card(state, tasks_x, width - 2 - tasks_x);
  draw_table(state, width, height);
  draw_footer(state, width, height);

  if (state->detail_open)
  {
    draw_detail(state, width, height);
  }

  if (state->dialog.open)
  {
    draw_dim(THEME_OVERLAY);
    draw_dialog(&state->dialog, width, height);
  }

  draw_present();
}
