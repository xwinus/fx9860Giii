#include <gint/display.h>
#include "paper_timer_view.h"

const char *const paper_stage_names[PAPER_STAGES] = {
	"Developer", "Stop bath", "Fixer 1", "Fixer 2",
};

static void draw_digit(int x, int digit)
{
	/* Seven segments, 21 x 32 pixels, with four-pixel strokes. */
	static const unsigned char masks[10] = {
		0x3f, 0x06, 0x5b, 0x4f, 0x66,
		0x6d, 0x7d, 0x07, 0x7f, 0x6f,
	};
	static const unsigned char segments[7][4] = {
		{4, 0, 16, 3}, {17, 4, 20, 13}, {17, 18, 20, 27},
		{4, 28, 16, 31}, {0, 18, 3, 27}, {0, 4, 3, 13},
		{4, 14, 16, 17},
	};
	for(int i = 0; i < 7; i++) {
		if(masks[digit] & (1 << i)) {
			const unsigned char *r = segments[i];
			drect(x + r[0], 14 + r[1], x + r[2], 14 + r[3], C_BLACK);
		}
	}
}

void paper_setup_draw(const ui_intfield fields[PAPER_STAGES], int selected,
	bool blink, bool invalid)
{
	dclear(C_WHITE);
	dtext(1, 1, C_BLACK, "Paper timer");
	dtext(75, 1, C_BLACK, "sec");
	dtext(97, 1, C_BLACK, "mm:ss");
	drect(0, 10, 127, 10, C_BLACK);
	for(int i = 0; i < PAPER_STAGES; i++) {
		int y = 13 + 10 * i;
		int seconds = fields[i].value;
		dtext(1, y, C_BLACK, paper_stage_names[i]);
		ui_intfield_draw(&fields[i], 92, y, i == selected);
		if(ui_intfield_valid(&fields[i]))
			dprint_opt(126, y, C_BLACK, C_NONE, DTEXT_RIGHT, DTEXT_TOP,
				"%02d:%02d", seconds / 60, seconds % 60);
		else
			dtext(97, y, C_BLACK, "--:--");
	}
	if(invalid)
		ui_footer("DEL:fix 1-5999 sec");
	else
		ui_footer(blink ? "F1:blink ON  EXE:go" : "F1:blink OFF EXE:go");
	dupdate();
}

void paper_timer_draw(const paper_timer *timer, bool flash)
{
	int seconds = paper_timer_seconds(timer);
	dclear(C_WHITE);
	drect(0, 0, 127, 10, C_BLACK);
	dprint_opt(64, 1, C_WHITE, C_NONE, DTEXT_CENTER, DTEXT_TOP,
		"%d/4 %s", timer->stage + 1, paper_stage_names[timer->stage]);
	draw_digit(10, seconds / 600);
	draw_digit(35, seconds / 60 % 10);
	draw_digit(72, seconds % 60 / 10);
	draw_digit(97, seconds % 10);
	drect(61, 22, 65, 26, C_BLACK);
	drect(61, 34, 65, 38, C_BLACK);

	const char *status = "READY";
	const char *hint = "EXE:start EXIT:setup";
	int color = C_BLACK;
	switch(timer->status) {
		case PAPER_RUNNING:
			status = "RUNNING F1:pause";
			hint = timer->stage == PAPER_STAGES - 1
				? "EXE:done EXIT:stop" : "EXE:next EXIT:stop";
			break;
		case PAPER_PAUSED:
			status = "PAUSED F1:resume";
			hint = timer->stage == PAPER_STAGES - 1
				? "EXE:done EXIT:stop" : "EXE:next EXIT:stop";
			break;
		case PAPER_WAITING:
			status = "BATH DONE";
			hint = "EXE:next EXIT:setup";
			break;
		case PAPER_FINISHED:
			status = "PRINT DONE";
			hint = "EXE:again EXIT:setup";
			break;
		case PAPER_READY:
			break;
	}
	if(timer->status == PAPER_WAITING || timer->status == PAPER_FINISHED) {
		drect(0, 48, 127, 63, C_BLACK);
		color = C_WHITE;
	}
	dtext_opt(64, 48, color, C_NONE, DTEXT_CENTER, DTEXT_TOP, status, -1);
	dtext_opt(64, 63, color, C_NONE, DTEXT_CENTER, DTEXT_BOTTOM, hint, -1);
	if(flash || timer->status == PAPER_PAUSED)
		drect(0, 0, 127, 63, C_INVERT);
	dupdate();
}
