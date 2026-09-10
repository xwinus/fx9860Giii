#ifndef TEST_GINT_TIMER_H
#define TEST_GINT_TIMER_H

#include <stdint.h>
#define TIMER_ANY (-1)
#define GINT_CALL_SET(pointer) (pointer)
int timer_configure(int timer, uint64_t delay, volatile int *callback);
void timer_start(int timer);
void timer_stop(int timer);

#endif
