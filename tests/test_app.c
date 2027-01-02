#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termbox2.h>
#include <unity.h>

#include "support/assertions.h"
#include "support/capture.h"

static bool realloc_fails;

#define realloc(memory, size) (realloc_fails ? NULL : realloc(memory, size))

#include "../src/ui/app.c"

#undef realloc

#define SECOND      1000000000ULL
#define MILLISECOND 1000000ULL
#define WORLD_SIZE  5
#define IDLE_FRAMES 20

static const char *const names[WORLD_SIZE] = {
    "alpha", "bravo", "charlie", "delta", "echo",
};

static Process world[WORLD_SIZE];
static int world_count;
static bool list_fails;
static bool system_fails;
static bool command_fails;
static int command_reads;
static int samples;
static unsigned long long now_ns;

static pid_t sent_pid;
static ControlAction sent_action;
static int send_result;

static int init_result;
static const char *known_term;
static int output_mode;
static bool draws_truecolor;
static int shutdowns;

static const struct tb_event *script;
static int script_length;
static int script_position;
static int idle_frames;

static int draws;
static bool saw_loading;
static bool saw_notice;
static char last_notice[VIEW_NOTICE_SIZE];
static char last_user[32];

unsigned long long clock_now_ns(void)
{
  return now_ns;
}

int platform_list_processes(ProcessList *list)
{
  if (list_fails)
  {
    return -1;
  }

  list->items = calloc(WORLD_SIZE, sizeof(Process));

  if (list->items == NULL)
  {
    return -1;
  }

  memcpy(list->items, world, sizeof(world));
  list->count = world_count;
  samples++;
  return 0;
}

int platform_read_system(SystemStats *stats)
{
  if (system_fails)
  {
    return -1;
  }

  memset(stats, 0, sizeof(*stats));
  stats->cpu_busy_ticks = (unsigned long long)samples * 25;
  stats->cpu_total_ticks = (unsigned long long)samples * 100;
  stats->cpu_count = 8;
  return 0;
}

int platform_read_command(pid_t pid, char *out, size_t out_size)
{
  command_reads++;

  if (command_fails)
  {
    return -1;
  }

  snprintf(out, out_size, "/bin/%d", pid);
  return 0;
}

void user_name(uid_t uid, char *out, size_t out_size)
{
  snprintf(out, out_size, "user%u", (unsigned int)uid);
}

bool control_is_protected(pid_t pid)
{
  return pid == 100;
}

int control_send(pid_t pid, ControlAction action)
{
  sent_pid = pid;
  sent_action = action;
  return send_result;
}

const char *control_signal_name(ControlAction action)
{
  return action == CONTROL_KILL ? "SIGKILL" : "SIGTERM";
}

void draw_set_truecolor(bool enabled)
{
  draws_truecolor = enabled;
}

void view_draw(ViewState *state)
{
  draws++;

  if (state->loading)
  {
    saw_loading = true;
  }

  if (state->notice[0] != '\0')
  {
    saw_notice = true;
  }

  snprintf(last_notice, sizeof(last_notice), "%s", state->notice);
  snprintf(last_user, sizeof(last_user), "%s", state->detail_user);
}

int tb_init(void)
{
  const char *term = getenv("TERM");

  if (known_term != NULL && (term == NULL || strcmp(term, known_term) != 0))
  {
    return term == NULL ? TB_ERR_NO_TERM : TB_ERR_UNSUPPORTED_TERM;
  }

  return init_result;
}

const char *tb_strerror(int error)
{
  return error == TB_ERR_INIT_OPEN ? "no terminal here" : "unknown terminal";
}

int tb_set_output_mode(int mode)
{
  output_mode = mode;
  return TB_OK;
}

int tb_shutdown(void)
{
  shutdowns++;
  return TB_OK;
}

int tb_peek_event(struct tb_event *event, int timeout_ms)
{
  if (idle_frames < IDLE_FRAMES)
  {
    idle_frames++;
    now_ns += (unsigned long long)timeout_ms * MILLISECOND;
    return TB_ERR_NO_EVENT;
  }

  idle_frames = 0;

  if (script_position < script_length)
  {
    *event = script[script_position];
    script_position++;
    return TB_OK;
  }

  memset(event, 0, sizeof(*event));
  event->type = TB_EVENT_KEY;
  event->key = TB_KEY_CTRL_C;
  return TB_OK;
}

static void reset(void)
{
  memset(world, 0, sizeof(world));

  for (int i = 0; i < WORLD_SIZE; i++)
  {
    world[i].pid = (i + 1) * 100;
    world[i].state = 'S';
    world[i].has_uid = true;
    world[i].uid = 501;
    world[i].has_usage = true;
    world[i].memory_bytes = (unsigned long long)(WORLD_SIZE - i) * 1024;
    snprintf(world[i].name, sizeof(world[i].name), "%s", names[i]);
  }

  world_count = WORLD_SIZE;
  realloc_fails = false;
  list_fails = false;
  system_fails = false;
  command_fails = false;
  command_reads = 0;
  samples = 0;
  now_ns = SECOND;
  sent_pid = 0;
  send_result = 0;
  init_result = TB_OK;
  known_term = NULL;
  shutdowns = 0;
  script_length = 0;
  script_position = 0;
  idle_frames = 0;
  draws = 0;
  saw_loading = false;
  saw_notice = false;
}

static void sample_later(App *app)
{
  now_ns += SECOND;
  sample(app);
}

static void start_loading(App *app)
{
  reset();
  memset(app, 0, sizeof(*app));
  app->view.processes = &app->processes;
  app->view.sort_key = SORT_PID;
  app->view.loading = true;
  app->running = true;
  sample(app);
}

static void start(App *app)
{
  start_loading(app);
  sample_later(app);
}

static void finish(App *app)
{
  process_list_free(&app->processes);
  free(app->view.visible);
}

static void press(App *app, uint32_t ch)
{
  struct tb_event event = {.type = TB_EVENT_KEY, .ch = ch};

  handle_key(app, &event);
}

static void press_key(App *app, uint16_t key)
{
  struct tb_event event = {.type = TB_EVENT_KEY, .key = key};

  handle_key(app, &event);
}

static void type_text(App *app, const char *text)
{
  for (int i = 0; text[i] != '\0'; i++)
  {
    press(app, (uint32_t)text[i]);
  }
}

static pid_t selected_pid(App *app)
{
  const Process *process = selected_process(app);

  return process != NULL ? process->pid : -1;
}

static void loads_until_the_second_sample(void)
{
  App app;

  start_loading(&app);
  TEST_ASSERT_TRUE(app.view.loading);
  TEST_ASSERT_EQUAL_INT(-1, selected_pid(&app));
  sample_later(&app);
  TEST_ASSERT_FALSE(app.view.loading);
  TEST_ASSERT_EQUAL_INT(100, selected_pid(&app));
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 25.0, app.view.cpu_percent);
  finish(&app);
}

static void ignores_actions_while_loading(void)
{
  App app;

  start_loading(&app);
  press(&app, '/');
  press(&app, 'p');
  press(&app, 'x');
  press_key(&app, TB_KEY_ENTER);
  TEST_ASSERT_FALSE(app.view.searching);
  TEST_ASSERT_FALSE(app.view.dialog.open);
  TEST_ASSERT_FALSE(app.view.detail_open);
  TEST_ASSERT_EQUAL_INT(0, sent_pid);
  finish(&app);
}

static void keeps_the_last_list_when_sampling_fails(void)
{
  App app;

  start(&app);
  list_fails = true;
  sample_later(&app);
  TEST_ASSERT_EQUAL_INT(WORLD_SIZE, app.processes.count);
  list_fails = false;
  system_fails = true;
  sample_later(&app);
  TEST_ASSERT_EQUAL_INT(WORLD_SIZE, app.processes.count);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 25.0, app.view.cpu_percent);
  finish(&app);
}

static void shows_nothing_when_memory_runs_out(void)
{
  App app;

  reset();
  realloc_fails = true;
  memset(&app, 0, sizeof(app));
  sample(&app);
  TEST_ASSERT_EQUAL_INT(0, app.view.visible_count);
  TEST_ASSERT_EQUAL_INT(-1, selected_pid(&app));
  finish(&app);
}

static void moves_the_selection(void)
{
  App app;

  start(&app);
  press(&app, 'j');
  press_key(&app, TB_KEY_ARROW_DOWN);
  TEST_ASSERT_EQUAL_INT(2, app.view.selected);
  press(&app, 'k');
  press_key(&app, TB_KEY_ARROW_UP);
  TEST_ASSERT_EQUAL_INT(0, app.view.selected);
  press_key(&app, TB_KEY_ARROW_UP);
  TEST_ASSERT_EQUAL_INT(0, app.view.selected);
  press_key(&app, TB_KEY_PGDN);
  TEST_ASSERT_EQUAL_INT(0, app.view.selected);
  press(&app, 'G');
  TEST_ASSERT_EQUAL_INT(WORLD_SIZE - 1, app.view.selected);
  press(&app, 'g');
  TEST_ASSERT_EQUAL_INT(0, app.view.selected);
  press_key(&app, TB_KEY_END);
  TEST_ASSERT_EQUAL_INT(WORLD_SIZE - 1, app.view.selected);
  press_key(&app, TB_KEY_HOME);
  TEST_ASSERT_EQUAL_INT(0, app.view.selected);
  finish(&app);
}

static void follows_the_selected_process(void)
{
  App app;

  start(&app);
  press(&app, 'j');
  press(&app, 'j');
  TEST_ASSERT_EQUAL_INT(300, selected_pid(&app));
  world[0].pid = 900;
  sample_later(&app);
  TEST_ASSERT_EQUAL_INT(300, selected_pid(&app));
  TEST_ASSERT_EQUAL_INT(1, app.view.selected);
  finish(&app);
}

static void put_a_process_on_top(App *app)
{
  world[WORLD_SIZE - 1].pid = 50;
  sample_later(app);
}

static void stays_at_the_top_until_a_process_is_chosen(void)
{
  App app;

  start(&app);
  TEST_ASSERT_EQUAL_INT(100, selected_pid(&app));
  put_a_process_on_top(&app);
  TEST_ASSERT_EQUAL_INT(0, app.view.selected);
  TEST_ASSERT_EQUAL_INT(50, selected_pid(&app));
  finish(&app);
}

static void ignores_a_choice_made_while_loading(void)
{
  App app;

  start_loading(&app);
  press(&app, 'j');
  press_key(&app, TB_KEY_ENTER);
  sample_later(&app);
  put_a_process_on_top(&app);
  TEST_ASSERT_EQUAL_INT(50, selected_pid(&app));
  finish(&app);
}

static void follows_a_process_after_an_action(void)
{
  const uint32_t actions[] = {'p', 'x', 'X'};

  for (int i = 0; i < 3; i++)
  {
    App app;

    start(&app);
    press(&app, actions[i]);
    put_a_process_on_top(&app);
    TEST_ASSERT_EQUAL_INT(100, selected_pid(&app));
    finish(&app);
  }
}

static void returns_to_the_top_after_a_jump_or_a_search(void)
{
  App app;

  start(&app);
  press(&app, 'j');
  press(&app, 'g');
  put_a_process_on_top(&app);
  TEST_ASSERT_EQUAL_INT(50, selected_pid(&app));
  press(&app, 'j');
  press(&app, '/');
  type_text(&app, "a");
  press_key(&app, TB_KEY_ENTER);
  TEST_ASSERT_EQUAL_INT(100, selected_pid(&app));
  world[1].pid = 60;
  sample_later(&app);
  TEST_ASSERT_EQUAL_INT(60, selected_pid(&app));
  finish(&app);
}

static void keeps_the_process_while_details_are_open(void)
{
  App app;

  start(&app);
  press_key(&app, TB_KEY_ENTER);
  put_a_process_on_top(&app);
  TEST_ASSERT_EQUAL_INT(100, selected_pid(&app));
  press(&app, 'g');
  TEST_ASSERT_EQUAL_INT(50, selected_pid(&app));
  press(&app, 'q');
  world[1].pid = 20;
  sample_later(&app);
  TEST_ASSERT_EQUAL_INT(50, selected_pid(&app));
  finish(&app);
}

static void stays_in_the_list_when_processes_exit(void)
{
  App app;

  start(&app);
  press(&app, 'G');
  world_count = 2;
  sample_later(&app);
  TEST_ASSERT_EQUAL_INT(1, app.view.selected);
  TEST_ASSERT_EQUAL_INT(200, selected_pid(&app));
  world_count = 0;
  sample_later(&app);
  TEST_ASSERT_EQUAL_INT(0, app.view.selected);
  TEST_ASSERT_EQUAL_INT(-1, selected_pid(&app));
  finish(&app);
}

static void selects_the_next_process_when_one_exits(void)
{
  App app;

  start(&app);
  press(&app, 'j');
  world[1].pid = 900;
  sample_later(&app);
  TEST_ASSERT_EQUAL_INT(1, app.view.selected);
  TEST_ASSERT_EQUAL_INT(300, selected_pid(&app));
  finish(&app);
}

static void sorts_by_the_chosen_column(void)
{
  const uint32_t keys[] = {'m', 'n', 'i', 'c'};
  const SortKey expected[] = {SORT_MEMORY, SORT_NAME, SORT_PID, SORT_CPU};
  App app;

  start(&app);

  for (int i = 0; i < 4; i++)
  {
    press(&app, 's');
    TEST_ASSERT_TRUE(app.view.sorting);
    press(&app, keys[i]);
    TEST_ASSERT_FALSE(app.view.sorting);
    TEST_ASSERT_EQUAL_INT(expected[i], app.view.sort_key);
  }

  finish(&app);
}

static void returns_to_the_top_after_sorting(void)
{
  App app;

  start(&app);
  press(&app, 'G');
  app.view.scroll = 2;
  press(&app, 's');
  TEST_ASSERT_EQUAL_INT(WORLD_SIZE - 1, app.view.selected);
  press(&app, 'm');
  TEST_ASSERT_EQUAL_INT(0, app.view.selected);
  TEST_ASSERT_EQUAL_INT(0, app.view.scroll);
  TEST_ASSERT_EQUAL_INT(100, selected_pid(&app));
  finish(&app);
}

static void closes_the_sort_choices_without_sorting(void)
{
  const uint32_t keys[] = {'s', 'q', 'x', 'j'};
  App app;

  start(&app);
  press(&app, 'j');

  for (int i = 0; i < 4; i++)
  {
    press(&app, 's');
    press(&app, keys[i]);
    TEST_ASSERT_FALSE(app.view.sorting);
  }

  press(&app, 's');
  press_key(&app, TB_KEY_ESC);
  TEST_ASSERT_FALSE(app.view.sorting);
  TEST_ASSERT_TRUE(app.running);
  TEST_ASSERT_FALSE(app.view.dialog.open);
  TEST_ASSERT_EQUAL_INT(SORT_PID, app.view.sort_key);
  TEST_ASSERT_EQUAL_INT(1, app.view.selected);
  press(&app, 's');
  press_key(&app, TB_KEY_CTRL_C);
  TEST_ASSERT_FALSE(app.running);
  finish(&app);
}

static void keeps_details_open_instead_of_sorting(void)
{
  App app;

  start(&app);
  press(&app, 'j');
  press_key(&app, TB_KEY_ENTER);
  press(&app, 's');
  TEST_ASSERT_FALSE(app.view.sorting);
  TEST_ASSERT_TRUE(app.view.detail_open);
  TEST_ASSERT_EQUAL_INT(200, selected_pid(&app));
  finish(&app);
}

static void sorts_while_loading(void)
{
  App app;

  start_loading(&app);
  press(&app, 's');
  press(&app, 'n');
  TEST_ASSERT_EQUAL_INT(SORT_NAME, app.view.sort_key);
  sample_later(&app);
  TEST_ASSERT_EQUAL_INT(100, selected_pid(&app));
  finish(&app);
}

static void pauses_and_resumes(void)
{
  App app;

  start(&app);
  press(&app, 'j');
  press(&app, 'p');
  TEST_ASSERT_EQUAL_INT(200, sent_pid);
  TEST_ASSERT_EQUAL_INT(CONTROL_PAUSE, sent_action);
  TEST_ASSERT_EQUAL_STRING("Paused bravo (PID 200)", app.view.notice);
  TEST_ASSERT_FALSE(app.view.notice_is_error);
  press(&app, 'p');
  TEST_ASSERT_EQUAL_INT(CONTROL_RESUME, sent_action);
  TEST_ASSERT_EQUAL_STRING("Resumed bravo (PID 200)", app.view.notice);
  finish(&app);
}

static void explains_why_a_pause_failed(void)
{
  App app;

  start(&app);
  send_result = CONTROL_PROTECTED;
  press(&app, 'p');
  TEST_ASSERT_EQUAL_STRING("Can't pause alpha: protected process",
                           app.view.notice);
  TEST_ASSERT_TRUE(app.view.notice_is_error);
  send_result = EPERM;
  app.processes.items[0].state = 'T';
  press(&app, 'p');
  ASSERT_CONTAINS("Can't resume alpha: ", app.view.notice);
  ASSERT_CONTAINS(strerror(EPERM), app.view.notice);
  finish(&app);
}

static void terminates_after_a_confirmation(void)
{
  App app;

  start(&app);
  press(&app, 'j');
  press(&app, 'x');
  TEST_ASSERT_TRUE(app.view.dialog.open);
  TEST_ASSERT_EQUAL_STRING("Terminate this process?", app.view.dialog.title);
  TEST_ASSERT_EQUAL_STRING("bravo", app.view.dialog.name);
  TEST_ASSERT_EQUAL_STRING(" (PID 200) will receive SIGTERM.",
                           app.view.dialog.message);
  TEST_ASSERT_EQUAL_STRING("Terminate", app.view.dialog.confirm);
  TEST_ASSERT_EQUAL_INT(0, sent_pid);
  press(&app, 'y');
  TEST_ASSERT_FALSE(app.view.dialog.open);
  TEST_ASSERT_EQUAL_INT(200, sent_pid);
  TEST_ASSERT_EQUAL_INT(CONTROL_TERMINATE, sent_action);
  TEST_ASSERT_EQUAL_STRING("Sent SIGTERM to bravo (PID 200)", app.view.notice);
  TEST_ASSERT_EQUAL_UINT64(now_ns + AFTER_SIGNAL_NS, app.next_sample_at);
  finish(&app);
}

static void kills_after_a_confirmation(void)
{
  App app;

  start(&app);
  press(&app, 'j');
  press(&app, 'X');
  TEST_ASSERT_EQUAL_STRING("Force kill this process?", app.view.dialog.title);
  TEST_ASSERT_EQUAL_STRING("Kill", app.view.dialog.confirm);
  press_key(&app, TB_KEY_ENTER);
  TEST_ASSERT_EQUAL_INT(CONTROL_KILL, sent_action);
  TEST_ASSERT_EQUAL_STRING("Sent SIGKILL to bravo (PID 200)", app.view.notice);
  finish(&app);
}

static void keeps_the_target_while_the_dialog_is_open(void)
{
  App app;

  start(&app);
  press(&app, 'j');
  press(&app, 'x');
  world_count = 1;
  sample_later(&app);
  press(&app, 'y');
  TEST_ASSERT_EQUAL_INT(200, sent_pid);
  finish(&app);
}

static void explains_why_ending_failed(void)
{
  App app;

  start(&app);
  send_result = ESRCH;
  press(&app, 'j');
  press(&app, 'x');
  press(&app, 'y');
  ASSERT_CONTAINS("Can't terminate bravo: ", app.view.notice);
  TEST_ASSERT_TRUE(app.view.notice_is_error);
  press(&app, 'X');
  press(&app, 'y');
  ASSERT_CONTAINS("Can't kill bravo: ", app.view.notice);
  finish(&app);
}

static void refuses_to_end_a_protected_process(void)
{
  App app;

  start(&app);
  press(&app, 'x');
  TEST_ASSERT_FALSE(app.view.dialog.open);
  TEST_ASSERT_EQUAL_STRING("Can't terminate alpha: protected process",
                           app.view.notice);
  press(&app, 'X');
  TEST_ASSERT_FALSE(app.view.dialog.open);
  TEST_ASSERT_EQUAL_STRING("Can't kill alpha: protected process",
                           app.view.notice);
  TEST_ASSERT_EQUAL_INT(0, sent_pid);
  finish(&app);
}

static void cancels_the_dialog(void)
{
  App app;

  start(&app);
  press(&app, 'j');
  press(&app, 'x');
  press(&app, 'z');
  TEST_ASSERT_TRUE(app.view.dialog.open);
  press(&app, 'n');
  TEST_ASSERT_FALSE(app.view.dialog.open);
  press(&app, 'x');
  press(&app, 'q');
  TEST_ASSERT_FALSE(app.view.dialog.open);
  press(&app, 'x');
  press_key(&app, TB_KEY_ESC);
  TEST_ASSERT_FALSE(app.view.dialog.open);
  TEST_ASSERT_TRUE(app.running);
  TEST_ASSERT_EQUAL_INT(0, sent_pid);
  press(&app, 'x');
  press_key(&app, TB_KEY_CTRL_C);
  TEST_ASSERT_FALSE(app.running);
  finish(&app);
}

static void filters_while_typing(void)
{
  App app;

  start(&app);
  press(&app, '/');
  TEST_ASSERT_TRUE(app.view.searching);
  type_text(&app, "a");
  TEST_ASSERT_EQUAL_INT(4, app.view.visible_count);
  type_text(&app, "r");
  TEST_ASSERT_EQUAL_INT(1, app.view.visible_count);
  TEST_ASSERT_EQUAL_INT(300, selected_pid(&app));
  press_key(&app, TB_KEY_BACKSPACE);
  TEST_ASSERT_EQUAL_STRING("a", app.view.query);
  press_key(&app, TB_KEY_BACKSPACE2);
  press_key(&app, TB_KEY_BACKSPACE2);
  TEST_ASSERT_EQUAL_STRING("", app.view.query);
  TEST_ASSERT_EQUAL_INT(WORLD_SIZE, app.view.visible_count);
  finish(&app);
}

static void accepts_only_printable_text(void)
{
  App app;

  start(&app);
  press(&app, '/');
  press_key(&app, TB_KEY_SPACE);
  press(&app, 0xE9);
  press_key(&app, TB_KEY_F1);
  TEST_ASSERT_EQUAL_STRING(" ", app.view.query);
  type_text(&app, "0123456789012345678901234567890123456789");
  TEST_ASSERT_EQUAL_INT(SEARCH_QUERY_SIZE - 1, strlen(app.view.query));
  finish(&app);
}

static void filters_by_status_as_it_changes(void)
{
  App app;

  start(&app);
  world[2].state = 'T';
  sample_later(&app);
  press(&app, '/');
  type_text(&app, "stopped");
  TEST_ASSERT_EQUAL_INT(1, app.view.visible_count);
  TEST_ASSERT_EQUAL_INT(300, selected_pid(&app));
  world[2].state = 'S';
  sample_later(&app);
  TEST_ASSERT_EQUAL_INT(0, app.view.visible_count);
  finish(&app);
}

static void moves_and_quits_while_searching(void)
{
  App app;

  start(&app);
  press(&app, '/');
  press_key(&app, TB_KEY_ARROW_DOWN);
  press_key(&app, TB_KEY_ARROW_DOWN);
  press_key(&app, TB_KEY_ARROW_UP);
  TEST_ASSERT_EQUAL_INT(1, app.view.selected);
  press_key(&app, TB_KEY_CTRL_C);
  TEST_ASSERT_FALSE(app.running);
  finish(&app);
}

static void keeps_the_filter_until_escape(void)
{
  App app;

  start(&app);
  press(&app, '/');
  type_text(&app, "echo");
  press_key(&app, TB_KEY_ENTER);
  TEST_ASSERT_FALSE(app.view.searching);
  sample_later(&app);
  TEST_ASSERT_EQUAL_INT(1, app.view.visible_count);
  press_key(&app, TB_KEY_ESC);
  TEST_ASSERT_EQUAL_INT(WORLD_SIZE, app.view.visible_count);
  TEST_ASSERT_TRUE(app.running);
  press_key(&app, TB_KEY_ESC);
  TEST_ASSERT_FALSE(app.running);
  finish(&app);
}

static void clears_the_search_with_escape(void)
{
  App app;

  start(&app);
  press(&app, '/');
  type_text(&app, "echo");
  press_key(&app, TB_KEY_ESC);
  TEST_ASSERT_FALSE(app.view.searching);
  TEST_ASSERT_EQUAL_STRING("", app.view.query);
  TEST_ASSERT_EQUAL_INT(WORLD_SIZE, app.view.visible_count);
  finish(&app);
}

static void opens_and_closes_details(void)
{
  App app;

  start(&app);
  press_key(&app, TB_KEY_ENTER);
  TEST_ASSERT_TRUE(app.view.detail_open);
  refresh_detail(&app);
  TEST_ASSERT_EQUAL_INT(100, app.view.detail_pid);
  TEST_ASSERT_EQUAL_STRING("user501", app.view.detail_user);
  TEST_ASSERT_EQUAL_STRING("/bin/100", app.view.detail_command);
  refresh_detail(&app);
  TEST_ASSERT_EQUAL_INT(1, command_reads);
  press(&app, '/');
  TEST_ASSERT_FALSE(app.view.searching);
  press(&app, 'j');
  refresh_detail(&app);
  TEST_ASSERT_EQUAL_STRING("/bin/200", app.view.detail_command);
  press_key(&app, TB_KEY_ENTER);
  TEST_ASSERT_FALSE(app.view.detail_open);
  press_key(&app, TB_KEY_ENTER);
  press_key(&app, TB_KEY_ESC);
  TEST_ASSERT_FALSE(app.view.detail_open);
  press_key(&app, TB_KEY_ENTER);
  press(&app, 'q');
  TEST_ASSERT_FALSE(app.view.detail_open);
  TEST_ASSERT_TRUE(app.running);
  finish(&app);
}

static void fills_in_missing_details(void)
{
  App app;

  start(&app);
  command_fails = true;
  app.processes.items[0].has_uid = false;
  press_key(&app, TB_KEY_ENTER);
  refresh_detail(&app);
  TEST_ASSERT_EQUAL_STRING("unknown", app.view.detail_user);
  TEST_ASSERT_EQUAL_STRING("[alpha]", app.view.detail_command);
  world_count = 0;
  sample_later(&app);
  refresh_detail(&app);
  TEST_ASSERT_EQUAL_INT(100, app.view.detail_pid);
  finish(&app);
}

static void closes_details_when_the_process_exits(void)
{
  App app;

  start(&app);
  press(&app, 'G');
  press_key(&app, TB_KEY_ENTER);
  world_count = 4;
  sample_later(&app);
  TEST_ASSERT_FALSE(app.view.detail_open);
  TEST_ASSERT_EQUAL_STRING("echo (PID 500) exited", app.view.notice);
  finish(&app);
}

static void quits_from_the_keyboard(void)
{
  App app;

  start(&app);
  press(&app, 'z');
  TEST_ASSERT_TRUE(app.running);
  press(&app, 'q');
  TEST_ASSERT_FALSE(app.running);
  app.running = true;
  press_key(&app, TB_KEY_CTRL_C);
  TEST_ASSERT_FALSE(app.running);
  finish(&app);
}

static void fails_without_a_terminal(void)
{
  reset();
  init_result = TB_ERR_INIT_OPEN;
  capture_start(stderr);
  TEST_ASSERT_EQUAL_INT(-1, app_run(SORT_CPU));
  ASSERT_CONTAINS("can't open the terminal: no terminal here", capture_stop());
  TEST_ASSERT_EQUAL_INT(0, draws);
}

static void treats_unknown_terminals_as_xterm(void)
{
  reset();
  known_term = "xterm-256color";
  setenv("TERM", "foot", 1);
  TEST_ASSERT_EQUAL_INT(0, app_run(SORT_CPU));
  TEST_ASSERT_EQUAL_STRING("xterm-256color", getenv("TERM"));
  unsetenv("TERM");
  TEST_ASSERT_EQUAL_INT(0, app_run(SORT_CPU));
  known_term = "something else";
  capture_start(stderr);
  TEST_ASSERT_EQUAL_INT(-1, app_run(SORT_CPU));
  ASSERT_CONTAINS("can't open the terminal: unknown terminal", capture_stop());
}

static void runs_until_the_user_quits(void)
{
  const struct tb_event events[] = {
      {.type = TB_EVENT_KEY, .ch = 'j'},
      {.type = TB_EVENT_KEY, .ch = 'p'},
      {.type = TB_EVENT_RESIZE},
      {.type = TB_EVENT_KEY, .key = TB_KEY_ENTER},
      {.type = TB_EVENT_KEY, .key = TB_KEY_ENTER},
      {.type = TB_EVENT_KEY, .ch = 'q'},
  };

  reset();
  script = events;
  script_length = sizeof(events) / sizeof(events[0]);
  TEST_ASSERT_EQUAL_INT(0, app_run(SORT_PID));
  TEST_ASSERT_EQUAL_INT(script_length, script_position);
  TEST_ASSERT_EQUAL_INT(1, shutdowns);
  TEST_ASSERT_TRUE(saw_loading);
  TEST_ASSERT_TRUE(saw_notice);
  TEST_ASSERT_EQUAL_STRING("", last_notice);
  TEST_ASSERT_EQUAL_STRING("user501", last_user);
  TEST_ASSERT_EQUAL_INT(200, sent_pid);
  TEST_ASSERT_GREATER_OR_EQUAL(5, samples);
}

static void expect_colors(const char *colorterm, bool truecolor)
{
  reset();

  if (colorterm == NULL)
  {
    unsetenv("COLORTERM");
  }
  else
  {
    setenv("COLORTERM", colorterm, 1);
  }

  TEST_ASSERT_EQUAL_INT(0, app_run(SORT_CPU));
  TEST_ASSERT_EQUAL_INT(truecolor ? TB_OUTPUT_TRUECOLOR : TB_OUTPUT_256,
                        output_mode);
  TEST_ASSERT_EQUAL_INT(truecolor, draws_truecolor);
}

static void detects_truecolor_terminals(void)
{
  unsetenv("STY");
  setenv("TERM", "xterm-256color", 1);
  expect_colors("truecolor", true);
  expect_colors("24bit", true);
  expect_colors("256color", false);
  expect_colors(NULL, false);
}

static void uses_fewer_colors_inside_screen(void)
{
  unsetenv("TMUX");
  setenv("TERM", "screen.xterm-256color", 1);
  expect_colors("truecolor", false);
  setenv("TMUX", "/tmp/tmux", 1);
  expect_colors("truecolor", true);
  setenv("STY", "1234.screen", 1);
  expect_colors("truecolor", false);
  unsetenv("STY");
  unsetenv("TMUX");
  unsetenv("TERM");
  expect_colors("truecolor", true);
  setenv("TERM", "xterm-256color", 1);
  expect_colors("truecolor", true);
}

int main(void)
{
  UNITY_BEGIN();
  RUN_TEST(loads_until_the_second_sample);
  RUN_TEST(ignores_actions_while_loading);
  RUN_TEST(keeps_the_last_list_when_sampling_fails);
  RUN_TEST(shows_nothing_when_memory_runs_out);
  RUN_TEST(moves_the_selection);
  RUN_TEST(follows_the_selected_process);
  RUN_TEST(stays_at_the_top_until_a_process_is_chosen);
  RUN_TEST(ignores_a_choice_made_while_loading);
  RUN_TEST(follows_a_process_after_an_action);
  RUN_TEST(returns_to_the_top_after_a_jump_or_a_search);
  RUN_TEST(keeps_the_process_while_details_are_open);
  RUN_TEST(stays_in_the_list_when_processes_exit);
  RUN_TEST(selects_the_next_process_when_one_exits);
  RUN_TEST(sorts_by_the_chosen_column);
  RUN_TEST(returns_to_the_top_after_sorting);
  RUN_TEST(closes_the_sort_choices_without_sorting);
  RUN_TEST(keeps_details_open_instead_of_sorting);
  RUN_TEST(sorts_while_loading);
  RUN_TEST(pauses_and_resumes);
  RUN_TEST(explains_why_a_pause_failed);
  RUN_TEST(terminates_after_a_confirmation);
  RUN_TEST(kills_after_a_confirmation);
  RUN_TEST(keeps_the_target_while_the_dialog_is_open);
  RUN_TEST(explains_why_ending_failed);
  RUN_TEST(refuses_to_end_a_protected_process);
  RUN_TEST(cancels_the_dialog);
  RUN_TEST(filters_while_typing);
  RUN_TEST(accepts_only_printable_text);
  RUN_TEST(filters_by_status_as_it_changes);
  RUN_TEST(moves_and_quits_while_searching);
  RUN_TEST(keeps_the_filter_until_escape);
  RUN_TEST(clears_the_search_with_escape);
  RUN_TEST(opens_and_closes_details);
  RUN_TEST(fills_in_missing_details);
  RUN_TEST(closes_details_when_the_process_exits);
  RUN_TEST(quits_from_the_keyboard);
  RUN_TEST(fails_without_a_terminal);
  RUN_TEST(treats_unknown_terminals_as_xterm);
  RUN_TEST(runs_until_the_user_quits);
  RUN_TEST(detects_truecolor_terminals);
  RUN_TEST(uses_fewer_colors_inside_screen);
  return UNITY_END();
}
