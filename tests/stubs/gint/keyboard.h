#ifndef TEST_GINT_KEYBOARD_H
#define TEST_GINT_KEYBOARD_H

#include <stddef.h>
enum {
	KEY_0 = 10, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9,
	KEY_DEL, KEY_UP, KEY_DOWN, KEY_EXE, KEY_EXIT, KEY_F1, KEY_F2,
};
enum { KEYEV_NONE, KEYEV_DOWN, KEYEV_UP, KEYEV_HOLD };
enum { GETKEY_NONE = 0, GETKEY_REP_ARROWS = 0x10 };
typedef struct { int key; int type; } key_event_t;
key_event_t getkey(void);
key_event_t getkey_opt(int options, volatile int *timeout);

#endif
