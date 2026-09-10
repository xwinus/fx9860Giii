#include <gint/display.h>
#include <gint/keyboard.h>
#include <gint/rtc.h>
#include <gint/timer.h>
#include "paper_timer_view.h"
#include "screens.h"
#include "ui.h"

/* User-selected ILFORD FB workflow at 20 C: MULTIGRADE 1+9,
 * ILFOSTOP 1+19, RAPID FIXER 1+4 in each bath (see README).
 * Editable values are retained while the add-in is open. */
static ui_intfield durations[PAPER_STAGES] = {
	{120, PAPER_MAX_SECONDS}, {30, PAPER_MAX_SECONDS},
	{60, PAPER_MAX_SECONDS}, {60, PAPER_MAX_SECONDS},
};

static bool configure_times(paper_timer *timer)
{
	int field = 0;
	bool editing = false;
	bool invalid = false;
	while(1) {
		dclear(C_WHITE);
		ui_title("Paper timer (sec)");
		for(int i = 0; i < PAPER_STAGES; i++) {
			int y = 13 + 10 * i;
			dprint(2, y, C_BLACK, "%c%s", i == field ? '>' : ' ',
				paper_stage_names[i]);
			dprint_opt(126, y, C_BLACK, C_NONE, DTEXT_RIGHT, DTEXT_TOP,
				"%d", durations[i].value);
		}
		ui_footer(invalid ? "Use 1-5999 seconds" : "EXE:ready EXIT:menu");
		dupdate();
		key_event_t ev = getkey_opt(GETKEY_REP_ARROWS, NULL);
		if(ev.key == KEY_EXIT)
			return false;
		if(ev.key == KEY_EXE) {
			int seconds[PAPER_STAGES];
			for(int i = 0; i < PAPER_STAGES; i++)
				seconds[i] = durations[i].value;
			if(paper_timer_init(timer, seconds, rtc_ticks()))
				return true;
			invalid = true;
		} else if(ev.key == KEY_UP || ev.key == KEY_DOWN) {
			field = (field + (ev.key == KEY_UP ? PAPER_STAGES - 1 : 1))
				% PAPER_STAGES;
			editing = false;
		} else {
			if(ui_key_digit(ev.key) >= 0 && !editing)
				durations[field].value = 0;
			if(ui_intfield_key(&durations[field], ev.key)) {
				editing = true;
				invalid = false;
			}
		}
	}
}

static void run_timer(paper_timer *timer)
{
	volatile int refresh = 0;
	/* This timer only wakes the UI. Elapsed time always comes from the RTC. */
	int ticker = timer_configure(TIMER_ANY, 50000, GINT_CALL_SET(&refresh));
	if(ticker < 0) {
		dclear(C_WHITE);
		ui_title("Timer unavailable");
		dtext(4, 25, C_BLACK, "Please try again.");
		ui_footer("Press EXIT");
		dupdate();
		while(getkey_opt(GETKEY_NONE, NULL).key != KEY_EXIT) {}
		return;
	}
	timer_start(ticker);
	int last_seconds = -1;
	int last_stage = -1;
	paper_timer_status last_status = PAPER_READY;
	while(1) {
		refresh = 0;
		paper_timer_update(timer, rtc_ticks());
		int seconds = paper_timer_seconds(timer);
		if(seconds != last_seconds || timer->status != last_status
			|| timer->stage != last_stage) {
			paper_timer_draw(timer);
			last_seconds = seconds;
			last_stage = timer->stage;
			last_status = timer->status;
		}
		/* No key repeats, OS task switching, or power-off during a session. */
		key_event_t ev = getkey_opt(GETKEY_NONE, &refresh);
		if(ev.type != KEYEV_DOWN)
			continue;
		if(ev.key == KEY_EXIT)
			break;
		if(ev.key == KEY_EXE)
			paper_timer_advance(timer, rtc_ticks());
		else if(ev.key == KEY_F1)
			paper_timer_pause(timer, rtc_ticks());
	}
	timer_stop(ticker);
}

void screen_paper_timer(void)
{
	paper_timer timer;
	while(configure_times(&timer))
		run_timer(&timer);
}
