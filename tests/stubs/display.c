#include <assert.h>
#include <stdarg.h>
#include <string.h>
#include <gint/display.h>
#include "display_spy.h"

FILE *trace;
display_frame frame;

bool frame_has(const char *text)
{
	for(int i = 0; i < frame.count; i++)
		if(!strcmp(frame.labels[i].text, text))
			return true;
	return false;
}

void dclear(int color)
{
	assert(color == C_WHITE);
	frame = (display_frame){0};
	if(trace) fprintf(trace, "C\n");
}

void drect(int x1, int y1, int x2, int y2, int color)
{
	assert(x1 >= 0 && x2 >= x1 && x2 < 128);
	assert(y1 >= 0 && y2 >= y1 && y2 < 64);
	if(color == C_INVERT) {
		assert(x1 == 0 && y1 == 0 && x2 == 127 && y2 == 63);
		frame.inverted = !frame.inverted;
	}
	if(trace) fprintf(trace, "R %d %d %d %d %d\n", x1, y1, x2, y2, color);
}

void dtext_opt(int x, int y, int fg, int bg, int horizontal, int vertical,
	const char *text, int size)
{
	(void)bg;
	assert(size == -1);
	int width = (int)strlen(text) * 6 - 1;
	if(horizontal == DTEXT_CENTER) x -= width / 2;
	if(horizontal == DTEXT_RIGHT) x -= width - 1;
	if(vertical == DTEXT_BOTTOM) y -= 6;
	assert(x >= 0 && x + width <= 128 && y >= 0 && y + 7 <= 64);
	assert(frame.count < 32 && strlen(text) < sizeof(frame.labels[0].text));
	draw_text *label = &frame.labels[frame.count++];
	*label = (draw_text){ .x = x, .y = y, .color = fg };
	strcpy(label->text, text);
	if(trace) fprintf(trace, "T %d %d %d %s\n", x, y, fg, text);
}

void dtext(int x, int y, int color, const char *text)
{
	dtext_opt(x, y, color, C_NONE, DTEXT_LEFT, DTEXT_TOP, text, -1);
}

void dprint_opt(int x, int y, int fg, int bg, int horizontal, int vertical,
	const char *format, ...)
{
	char text[128];
	va_list args;
	va_start(args, format);
	vsnprintf(text, sizeof(text), format, args);
	va_end(args);
	dtext_opt(x, y, fg, bg, horizontal, vertical, text, -1);
}

void dprint(int x, int y, int color, const char *format, ...)
{
	char text[128];
	va_list args;
	va_start(args, format);
	vsnprintf(text, sizeof(text), format, args);
	va_end(args);
	dtext(x, y, color, text);
}

void dupdate(void)
{
	inspect_frame();
	if(trace) fprintf(trace, "U\n");
}
