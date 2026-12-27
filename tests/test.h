#ifndef PROCESSIK_TEST_H
#define PROCESSIK_TEST_H

#include <stdbool.h>

#define RUN(test) test_run(#test, test)

#define CHECK(condition) test_check(condition, #condition, __FILE__, __LINE__)

#define CHECK_INT(actual, expected)                                            \
  test_check_int(actual, expected, #actual, __FILE__, __LINE__)

#define CHECK_NUMBER(actual, expected)                                         \
  test_check_number(actual, expected, #actual, __FILE__, __LINE__)

#define CHECK_TEXT(actual, expected)                                           \
  test_check_text(actual, expected, #actual, __FILE__, __LINE__)

#define CHECK_CONTAINS(text, part)                                             \
  test_check_contains(text, part, __FILE__, __LINE__)

void test_run(const char *name, void (*test)(void));

void test_check(bool passed, const char *what, const char *file, int line);

void test_check_int(long long actual, long long expected, const char *what,
                    const char *file, int line);

void test_check_number(double actual, double expected, const char *what,
                       const char *file, int line);

void test_check_text(const char *actual, const char *expected, const char *what,
                     const char *file, int line);

void test_check_contains(const char *text, const char *part, const char *file,
                         int line);

int test_finish(const char *suite);

#endif
