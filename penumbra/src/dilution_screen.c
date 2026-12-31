#include <gint/display.h>
#include <gint/keyboard.h>
#include "dilution.h"
#include "screens.h"
#include "ui.h"

static void draw_amount(int y, const char *label, int tenths)
{
	dtext(3, y, C_BLACK, label);
	dprint_opt(125, y, C_BLACK, C_NONE, DTEXT_RIGHT, DTEXT_TOP,
		"%d.%d ml", tenths / 10, tenths % 10);
}

void screen_dilution(void)
{
	static int saved_parts = 9, saved_ml = 500;
	ui_intfield fields[] = {
		{ .value = saved_parts, .min = 0, .max = DILUTION_MAX_PARTS },
		{ .value = saved_ml, .min = 1, .max = DILUTION_MAX_ML },
	};
	int field = 0;

	while(1) {
		dclear(C_WHITE);
		ui_title("Chem dilution");
		dtext(3, 13, C_BLACK, "Dilution 1 +");
		dtext(3, 23, C_BLACK, "Volume (ml)");
		ui_intfield_draw(&fields[0], 124, 13, field == 0);
		ui_intfield_draw(&fields[1], 124, 23, field == 1);
		drect(0, 32, 127, 32, C_BLACK);

		dilution_result mix;
		bool valid = dilution_calculate(fields[0].value, fields[1].value, &mix);
		if(valid) {
			if(mix.stock_tenths == 0)
				dtext(3, 34, C_BLACK, "Stock below 0.1 ml");
			else {
				draw_amount(34, "Stock", mix.stock_tenths);
				draw_amount(44, "Water", mix.water_tenths);
			}
		} else {
			if(!ui_intfield_valid(&fields[0]))
				dtext(3, 34, C_BLACK, "Use 0-999 parts");
			if(!ui_intfield_valid(&fields[1]))
				dtext(3, 44, C_BLACK, "Use 1-9999 ml");
		}
		ui_shortcuts("1+X", "ml", "EXIT:menu");
		dupdate();

		int key = getkey().key;
		if(key == KEY_EXIT) {
			if(valid) {
				saved_parts = fields[0].value;
				saved_ml = fields[1].value;
			}
			return;
		}
		if(key == KEY_UP || key == KEY_DOWN || key == KEY_F1 || key == KEY_F2) {
			fields[field].editing = false;
			field = (key == KEY_DOWN || key == KEY_F2);
		} else {
			ui_intfield_key(&fields[field], key);
		}
	}
}
