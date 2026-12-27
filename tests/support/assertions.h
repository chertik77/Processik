#ifndef PROCESSIK_TEST_ASSERTIONS_H
#define PROCESSIK_TEST_ASSERTIONS_H

#define ASSERT_CONTAINS(part, text) assert_contains(part, text, __LINE__)

void assert_contains(const char *part, const char *text, int line);

#endif
