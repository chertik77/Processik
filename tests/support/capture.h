#ifndef PROCESSIK_TEST_CAPTURE_H
#define PROCESSIK_TEST_CAPTURE_H

#include <stdio.h>

void capture_start(FILE *stream);

const char *capture_stop(void);

#endif
