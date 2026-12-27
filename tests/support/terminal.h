#ifndef PROCESSIK_TEST_TERMINAL_H
#define PROCESSIK_TEST_TERMINAL_H

#include <stdbool.h>
#include <stdint.h>

#define TERMINAL_COLOR 0x00FFFFFFU

void terminal_open(int width, int height);

void terminal_close(void);

uint32_t terminal_glyph(int x, int y);

uint32_t terminal_foreground(int x, int y);

uint32_t terminal_background(int x, int y);

bool terminal_find(const char *text, int *x, int *y);

uint32_t terminal_color_of(const char *text);

const char *terminal_text(void);

#endif
