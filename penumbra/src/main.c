#include <gint/display.h>
#include <gint/keyboard.h>
#include "ui.h"
#include "screens.h"

typedef struct {
	const char *name;
	int shortcut;
	void (*run)(void);
} menu_item;

static const menu_item items[] = {
	{ "Chemistry dilution", KEY_F1, screen_dilution },
	{ "Paper timer", KEY_F2, screen_paper_timer },
};
#define NITEMS ((int)(sizeof(items) / sizeof(items[0])))

int main(void)
{
	int sel = 0;

	while(1) {
		dclear(C_WHITE);
		ui_title("PENUMBRA");
		for(int i = 0; i < NITEMS; i++) {
			int y = 18 + i * 16;
			if(i == sel)
				drect(0, y - 3, 127, y + 9, C_BLACK);
			dtext(5, y, i == sel ? C_WHITE : C_BLACK, items[i].name);
		}
		ui_shortcuts("MIX", "TMR", "EXE:open");
		dupdate();

		int key = getkey().key;
		if(key == KEY_EXIT)
			return 1;
		if(key == KEY_UP || key == KEY_DOWN) {
			sel = (sel + (key == KEY_UP ? NITEMS - 1 : 1)) % NITEMS;
		} else if(key == KEY_EXE) {
			items[sel].run();
		} else {
			for(int i = 0; i < NITEMS; i++) {
				if(key == items[i].shortcut) {
					sel = i;
					items[sel].run();
					break;
				}
			}
		}
	}
}
