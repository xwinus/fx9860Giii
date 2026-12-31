#ifndef PENUMBRA_UI_H
#define PENUMBRA_UI_H

#include <stdbool.h>

void ui_title(const char *title);
void ui_footer(const char *hint);
/* Three-character labels aligned with F1 and F2, plus a right-hand hint. */
void ui_shortcuts(const char *first, const char *second, const char *hint);

typedef struct {
	int value;
	int min;
	int max;
	bool editing;
} ui_intfield;

bool ui_intfield_valid(const ui_intfield *field);
void ui_intfield_key(ui_intfield *field, int key);
void ui_intfield_draw(const ui_intfield *field, int right, int y, bool selected);

#endif
