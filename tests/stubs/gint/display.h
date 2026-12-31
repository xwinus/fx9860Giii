#ifndef TEST_GINT_DISPLAY_H
#define TEST_GINT_DISPLAY_H

enum { C_WHITE, C_BLACK, C_NONE, C_INVERT };
enum { DTEXT_LEFT, DTEXT_CENTER, DTEXT_RIGHT };
enum { DTEXT_TOP, DTEXT_MIDDLE, DTEXT_BOTTOM };
void dclear(int color);
void drect(int x1, int y1, int x2, int y2, int color);
void dtext(int x, int y, int color, const char *text);
void dtext_opt(int x, int y, int fg, int bg, int horizontal, int vertical,
	const char *text, int size);
void dprint(int x, int y, int color, const char *format, ...);
void dprint_opt(int x, int y, int fg, int bg, int horizontal, int vertical,
	const char *format, ...);
void dupdate(void);

#endif
