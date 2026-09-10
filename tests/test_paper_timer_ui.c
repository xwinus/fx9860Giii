#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <gint/display.h>
#include <gint/keyboard.h>
#include <gint/rtc.h>
#include <gint/timer.h>
#include "paper_timer_view.h"
#include "screens.h"

typedef struct { int key; int type; uint32_t tick; } input;
#define PRESS(key, tick) {key, KEYEV_DOWN, tick}
#define TICK(tick) {0, KEYEV_NONE, tick}

static const input *events;
static size_t event_count, event_index;
static uint32_t now;
static int timer_id, starts, stops, warnings, finished, paused;
static int stage_seen[PAPER_STAGES];
static int setup_seconds[PAPER_STAGES];
static FILE *trace;

uint32_t rtc_ticks(void) { return now; }

int timer_configure(int timer, uint64_t delay, volatile int *callback)
{
	assert(timer == TIMER_ANY && delay == 50000 && callback);
	return timer_id;
}

void timer_start(int timer) { assert(timer == timer_id); starts++; }
void timer_stop(int timer) { assert(timer == timer_id); stops++; }

key_event_t getkey_opt(int options, volatile int *timeout)
{
	assert(event_index < event_count);
	if(timeout)
		assert(options == GETKEY_NONE);
	input ev = events[event_index++];
	now = ev.tick;
	if(ev.type == KEYEV_NONE) {
		assert(timeout);
		*timeout = 1;
	}
	return (key_event_t){ .key = ev.key, .type = ev.type };
}

void dclear(int color)
{
	assert(color == C_WHITE);
	if(trace) fprintf(trace, "C\n");
}

void drect(int x1, int y1, int x2, int y2, int color)
{
	assert(x1 >= 0 && x2 >= x1 && x2 < 128);
	assert(y1 >= 0 && y2 >= y1 && y2 < 64);
	if(trace) fprintf(trace, "R %d %d %d %d %d\n", x1, y1, x2, y2, color);
}

void dtext_opt(int x, int y, int fg, int bg, int horizontal, int vertical,
	const char *text, int size)
{
	(void)bg;
	assert(size == -1);
	if(horizontal == DTEXT_RIGHT && y >= 13 && y <= 43) {
		int stage = (y - 13) / 10;
		if(setup_seconds[stage] < 0) setup_seconds[stage] = atoi(text);
	}
	int width = (int)strlen(text) * 6 - 1;
	if(horizontal == DTEXT_CENTER) x -= width / 2;
	if(horizontal == DTEXT_RIGHT) x -= width - 1;
	if(vertical == DTEXT_BOTTOM) y -= 6;
	assert(x >= 0 && x + width <= 128 && y >= 0 && y + 7 <= 64);
	if(strstr(text, "1-5999")) warnings++;
	if(!strcmp(text, "PRINT DONE")) finished++;
	if(!strcmp(text, "PAUSED F1:resume")) paused++;
	for(int i = 0; i < PAPER_STAGES; i++) {
		if(text[0] == '1' + i && text[1] == '/') stage_seen[i]++;
	}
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

void dupdate(void) { if(trace) fprintf(trace, "U\n"); }

static void run_inputs(const input *script, size_t count, int resource)
{
	events = script;
	event_count = count;
	event_index = 0;
	now = 0;
	timer_id = resource;
	starts = stops = warnings = finished = paused = 0;
	memset(stage_seen, 0, sizeof(stage_seen));
	for(int i = 0; i < PAPER_STAGES; i++) setup_seconds[i] = -1;
	screen_paper_timer();
	assert(event_index == event_count);
}

static void test_four_bath_session(void)
{
	const input script[] = {
		PRESS(KEY_EXE, 0), PRESS(KEY_EXE, 0),
		TICK(120 * 128), PRESS(KEY_EXE, 130 * 128),
		{KEY_EXE, KEYEV_HOLD, 131 * 128},
		TICK(160 * 128), PRESS(KEY_EXE, 170 * 128),
		TICK(230 * 128), PRESS(KEY_EXE, 240 * 128),
		TICK(300 * 128), PRESS(KEY_EXE, 310 * 128),
		PRESS(KEY_EXIT, 311 * 128), PRESS(KEY_EXIT, 311 * 128),
	};
	run_inputs(script, sizeof(script) / sizeof(script[0]), 3);
	assert(starts == 1 && stops == 1 && finished == 1);
	const int expected_seconds[] = {120, 30, 60, 60};
	for(int i = 0; i < PAPER_STAGES; i++) {
		assert(stage_seen[i] > 0);
		assert(setup_seconds[i] == expected_seconds[i]);
	}
}

static void test_pause_and_abort_release_timer(void)
{
	const input script[] = {
		PRESS(KEY_EXE, 0), PRESS(KEY_EXE, 0),
		PRESS(KEY_F1, 128), TICK(100 * 128), PRESS(KEY_F1, 200 * 128),
		PRESS(KEY_EXIT, 201 * 128), PRESS(KEY_EXIT, 201 * 128),
	};
	run_inputs(script, sizeof(script) / sizeof(script[0]), 3);
	assert(paused == 1 && starts == 1 && stops == 1 && finished == 0);
}

static void test_invalid_input_can_be_corrected(void)
{
	const input script[] = {
		PRESS(KEY_0, 0), PRESS(KEY_EXE, 0),
		PRESS(KEY_1, 0), PRESS(KEY_2, 0), PRESS(KEY_0, 0),
		PRESS(KEY_EXE, 0), PRESS(KEY_EXIT, 0), PRESS(KEY_EXIT, 0),
	};
	run_inputs(script, sizeof(script) / sizeof(script[0]), 3);
	assert(warnings == 1 && starts == 1 && stops == 1);
}

static void test_timer_allocation_error(void)
{
	const input script[] = {
		PRESS(KEY_EXE, 0), PRESS(KEY_EXIT, 0), PRESS(KEY_EXIT, 0),
	};
	run_inputs(script, sizeof(script) / sizeof(script[0]), -1);
	assert(starts == 0 && stops == 0);
}

static void test_render_limits(void)
{
	int durations[] = {5999, 1, 1, 1};
	paper_timer timer;
	assert(paper_timer_init(&timer, durations, 0));
	paper_timer_draw(&timer);
	assert(paper_timer_advance(&timer, 0));
	for(int seconds = 0; seconds <= PAPER_MAX_SECONDS; seconds++) {
		timer.remaining_ticks = seconds * 128;
		paper_timer_draw(&timer);
	}
}

static void test_equal_durations_redraw_next_stage(void)
{
	const input script[] = {
		PRESS(KEY_1, 0), PRESS(KEY_DOWN, 0),
		PRESS(KEY_1, 0), PRESS(KEY_DOWN, 0),
		PRESS(KEY_1, 0), PRESS(KEY_DOWN, 0), PRESS(KEY_1, 0),
		PRESS(KEY_EXE, 0), PRESS(KEY_EXE, 0),
		PRESS(KEY_EXE, 128), PRESS(KEY_EXE, 256), PRESS(KEY_EXE, 384),
		TICK(512), PRESS(KEY_EXIT, 512), PRESS(KEY_EXIT, 512),
	};
	run_inputs(script, sizeof(script) / sizeof(script[0]), 3);
	for(int i = 0; i < PAPER_STAGES; i++) assert(stage_seen[i] > 0);
	assert(finished == 1 && starts == 1 && stops == 1);
}

static void test_early_exe_and_held_key(void)
{
	const input script[] = {
		PRESS(KEY_EXE, 0), PRESS(KEY_EXE, 0), PRESS(KEY_EXE, 5 * 128),
		{KEY_EXE, KEYEV_HOLD, 5 * 128},
		{KEY_EXE, KEYEV_HOLD, 5 * 128},
		PRESS(KEY_EXIT, 5 * 128), PRESS(KEY_EXIT, 5 * 128),
	};
	run_inputs(script, sizeof(script) / sizeof(script[0]), 3);
	assert(stage_seen[1] == 1 && stage_seen[2] == 0);
	assert(starts == 1 && stops == 1 && finished == 0);
}

static void test_early_exe_from_pause_and_final_bath(void)
{
	const input script[] = {
		PRESS(KEY_EXE, 0), PRESS(KEY_EXE, 0), PRESS(KEY_F1, 128),
		PRESS(KEY_EXE, 2 * 128), PRESS(KEY_EXE, 3 * 128),
		PRESS(KEY_EXE, 4 * 128), PRESS(KEY_EXE, 5 * 128),
		{KEY_EXE, KEYEV_HOLD, 6 * 128},
		PRESS(KEY_EXIT, 6 * 128), PRESS(KEY_EXIT, 6 * 128),
	};
	run_inputs(script, sizeof(script) / sizeof(script[0]), 3);
	assert(paused == 1 && finished == 1);
	assert(stage_seen[0] == 3); /* Ready, running, paused; no new print. */
	for(int i = 1; i < PAPER_STAGES; i++) assert(stage_seen[i] > 0);
	assert(starts == 1 && stops == 1);
}

int main(void)
{
	const char *path = getenv("PAPER_RENDER_TRACE");
	if(path) { trace = fopen(path, "w"); assert(trace); }
	test_four_bath_session();
	test_pause_and_abort_release_timer();
	test_invalid_input_can_be_corrected();
	test_timer_allocation_error();
	test_early_exe_and_held_key();
	test_early_exe_from_pause_and_final_bath();
	test_equal_durations_redraw_next_stage();
	if(trace) { fclose(trace); trace = NULL; }
	test_render_limits();
	puts("paper_timer_ui: 8 tests passed");
	return 0;
}
