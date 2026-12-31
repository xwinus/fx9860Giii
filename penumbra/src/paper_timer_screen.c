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
static int durations[PAPER_STAGES] = {120, 30, 60, 60};
static bool blink = true;

static bool configure_times(paper_timer *timer)
{
	ui_intfield fields[PAPER_STAGES];
	for(int i = 0; i < PAPER_STAGES; i++)
		fields[i] = (ui_intfield){
			.value = durations[i], .min = 1, .max = PAPER_MAX_SECONDS,
		};
	int field = 0;
	while(1) {
		int invalid = -1;
		for(int i = 0; i < PAPER_STAGES; i++) {
			if(!ui_intfield_valid(&fields[i])) {
				invalid = i;
				break;
			}
		}
		paper_setup_draw(fields, field, blink, invalid >= 0);
		int key = getkey_opt(GETKEY_REP_ARROWS, NULL).key;
		if(key == KEY_EXIT || key == KEY_EXE) {
			if(invalid < 0) {
				for(int i = 0; i < PAPER_STAGES; i++)
					durations[i] = fields[i].value;
			}
			if(key == KEY_EXIT)
				return false;
			if(invalid < 0)
				return paper_timer_init(timer, durations, rtc_ticks());
			fields[field].editing = false;
			field = invalid;
		} else if(key == KEY_UP || key == KEY_DOWN) {
			fields[field].editing = false;
			field = (field + (key == KEY_UP ? PAPER_STAGES - 1 : 1))
				% PAPER_STAGES;
		} else if(key == KEY_F1) {
			blink = !blink;
		} else {
			ui_intfield_key(&fields[field], key);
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
	bool last_flash = false;
	uint32_t alert_start = 0;
	while(1) {
		refresh = 0;
		uint32_t now = rtc_ticks();
		paper_timer_update(timer, now);
		if(timer->status != last_status)
			alert_start = now;
		bool done = timer->status == PAPER_WAITING || timer->status == PAPER_FINISHED;
		/* A full blink lasts one second. A day contains whole periods. */
		bool flash = blink && done && (now + PAPER_TICKS_PER_DAY - alert_start)
			% PAPER_TICKS_PER_SECOND < PAPER_TICKS_PER_SECOND / 2;
		int seconds = paper_timer_seconds(timer);
		if(seconds != last_seconds || timer->status != last_status
			|| timer->stage != last_stage || flash != last_flash) {
			paper_timer_draw(timer, flash);
			last_flash = flash;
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
