#include <gint/display.h>
#include <gint/keyboard.h>
#include "ui.h"

void ui_title(const char *title)
{
	dtext_opt(64, 1, C_BLACK, C_NONE, DTEXT_CENTER, DTEXT_TOP, title, -1);
	drect(0, 10, 127, 10, C_BLACK);
}

void ui_footer(const char *hint)
{
	dtext_opt(64, 63, C_BLACK, C_NONE, DTEXT_CENTER, DTEXT_BOTTOM, hint, -1);
}

void ui_shortcuts(const char *first, const char *second, const char *hint)
{
	drect(0, 55, 19, 63, C_BLACK);
	drect(21, 55, 40, 63, C_BLACK);
	dtext(1, 56, C_WHITE, first);
	dtext(22, 56, C_WHITE, second);
	dtext_opt(126, 56, C_BLACK, C_NONE, DTEXT_RIGHT, DTEXT_TOP, hint, -1);
}

static int ui_key_digit(int key)
{
	switch(key) {
		case KEY_0: return 0;
		case KEY_1: return 1;
		case KEY_2: return 2;
		case KEY_3: return 3;
		case KEY_4: return 4;
		case KEY_5: return 5;
		case KEY_6: return 6;
		case KEY_7: return 7;
		case KEY_8: return 8;
		case KEY_9: return 9;
		default:    return -1;
	}
}

bool ui_intfield_valid(const ui_intfield *field)
{
	return field->value >= field->min && field->value <= field->max;
}

void ui_intfield_key(ui_intfield *field, int key)
{
	int digit = ui_key_digit(key);
	if(key == KEY_DEL) {
		field->value /= 10;
		field->editing = true;
	} else if(digit >= 0) {
		/* Latch the first excessive digit until DEL or reselection. */
		if(field->editing && field->value > field->max)
			return;
		if(!field->editing)
			field->value = 0;
		field->value = field->value * 10 + digit;
		field->editing = true;
	}
}

void ui_intfield_draw(const ui_intfield *field, int right, int y, bool selected)
{
	if(selected)
		drect(right - 30, y - 1, right + 1, y + 7, C_BLACK);
	dprint_opt(right, y, selected ? C_WHITE : C_BLACK, C_NONE,
		DTEXT_RIGHT, DTEXT_TOP, "%d", field->value);
	if(!ui_intfield_valid(field))
		dtext(right - 37, y, C_BLACK, "!");
}
