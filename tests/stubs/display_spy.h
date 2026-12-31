#ifndef DISPLAY_SPY_H
#define DISPLAY_SPY_H

#include <stdbool.h>
#include <stdio.h>

typedef struct {
	int x, y, color;
	char text[128];
} draw_text;

typedef struct {
	draw_text labels[32];
	int count;
	bool inverted;
} display_frame;

extern FILE *trace;
extern display_frame frame;
bool frame_has(const char *text);
void inspect_frame(void);

#endif
