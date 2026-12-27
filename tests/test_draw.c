#include "support/terminal.h"
#include "test.h"
#include "ui/draw.h"

static void stops_at_text_cut_inside_a_character(void)
{
  const char cut[] = "ab\xE2";

  CHECK_INT(draw_text_width("ab\u2026"), 3);
  CHECK_INT(draw_text_width(cut), 2);
}

int main(void)
{
  terminal_open(40, 12);
  RUN(stops_at_text_cut_inside_a_character);
  terminal_close();
  return test_finish("draw");
}
