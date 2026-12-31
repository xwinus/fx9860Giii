#include <assert.h>
#include "display_spy.h"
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

static int flashes, done_frames, inverted_pauses, invalid_selected;
static bool saw_max_time;

void inspect_frame(void)
{
	if(frame_has("BATH DONE") || frame_has("PRINT DONE")) {
		done_frames++;
		if(frame.inverted) flashes++;
	} else if(frame_has("PAUSED F1:resume")) {
		paused++;
		if(frame.inverted) inverted_pauses++;
	} else {
		assert(!frame.inverted);
	}
	if(frame_has("PRINT DONE")) finished++;
	if(frame_has("99:59")) saw_max_time = true;
	if(frame_has("!")) {
		warnings++;
		assert(frame_has("--:--") && frame_has("DEL:fix 1-5999 sec"));
	}
	for(int j = 0; j < frame.count; j++) {
		draw_text *label = &frame.labels[j];
		const char *text = label->text;
		if(!strcmp(text, "6000") && label->color == C_WHITE)
			invalid_selected++;
		for(int i = 0; i < PAPER_STAGES; i++) {
			if(text[0] == '1' + i && text[1] == '/') stage_seen[i]++;
			if(label->y == 13 + 10 * i && label->x >= 62 && label->x < 93
				&& setup_seconds[i] < 0)
				setup_seconds[i] = atoi(text);
		}
	}
}

static void run_inputs(const input *script, size_t count, int resource)
{
	events = script;
	event_count = count;
	event_index = 0;
	now = 0;
	timer_id = resource;
	starts = stops = warnings = finished = paused = 0;
	flashes = done_frames = inverted_pauses = invalid_selected = 0;
	saw_max_time = false;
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
	assert(flashes == 4 && done_frames == 4);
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
	assert(paused == 1 && inverted_pauses == 1 && starts == 1 && stops == 1 && finished == 0);
}

static void test_invalid_input_can_be_corrected(void)
{
	const input script[] = {
		PRESS(KEY_0, 0), PRESS(KEY_EXE, 0),
		PRESS(KEY_1, 0), PRESS(KEY_2, 0), PRESS(KEY_0, 0),
		PRESS(KEY_EXE, 0), PRESS(KEY_EXIT, 0), PRESS(KEY_EXIT, 0),
	};
	run_inputs(script, sizeof(script) / sizeof(script[0]), 3);
	assert(warnings == 2 && starts == 1 && stops == 1);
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
	paper_timer_draw(&timer, false);
	assert(paper_timer_advance(&timer, 0));
	for(int seconds = 0; seconds <= PAPER_MAX_SECONDS; seconds++) {
		timer.remaining_ticks = seconds * 128;
		paper_timer_draw(&timer, false);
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

static void test_blink_half_second_across_midnight(void)
{
	uint32_t start = PAPER_TICKS_PER_DAY - 160;
	const input script[] = {
		PRESS(KEY_1, 0), PRESS(KEY_EXE, 0), PRESS(KEY_EXE, start),
		TICK(start + 128), TICK(31), TICK(32), TICK(96),
		PRESS(KEY_EXE, 100), PRESS(KEY_EXIT, 101), PRESS(KEY_EXIT, 102),
	};
	run_inputs(script, sizeof(script) / sizeof(script[0]), 3);
	assert(done_frames == 3 && flashes == 2);
	assert(stage_seen[1] == 1);
}

static void test_blink_disabled_and_restored(void)
{
	const input script[] = {
		PRESS(KEY_F1, 0), PRESS(KEY_1, 0), PRESS(KEY_EXE, 0), PRESS(KEY_EXE, 0),
		TICK(128), TICK(192), TICK(256), PRESS(KEY_EXIT, 300),
		PRESS(KEY_EXE, 300), PRESS(KEY_EXE, 300), TICK(428),
		PRESS(KEY_EXIT, 429), PRESS(KEY_F1, 430), PRESS(KEY_EXIT, 430),
	};
	run_inputs(script, sizeof(script) / sizeof(script[0]), 3);
	assert(done_frames == 2 && flashes == 0);
	assert(starts == 2 && stops == 2);
}

static void test_invalid_entry_never_starts_or_flashes(void)
{
	const input script[] = {
		PRESS(KEY_6, 0), PRESS(KEY_0, 0), PRESS(KEY_0, 0), PRESS(KEY_0, 0),
		PRESS(KEY_DOWN, 0), PRESS(KEY_EXE, 0), PRESS(KEY_EXIT, 0),
	};
	run_inputs(script, sizeof(script) / sizeof(script[0]), 3);
	assert(warnings == 3 && invalid_selected == 2);
	assert(starts == 0 && flashes == 0);
}

static void test_setup_limit_and_preview(void)
{
	const input script[] = {
		PRESS(KEY_5, 0), PRESS(KEY_9, 0), PRESS(KEY_9, 0), PRESS(KEY_9, 0),
		PRESS(KEY_EXE, 0), PRESS(KEY_EXIT, 0), PRESS(KEY_EXIT, 0),
	};
	run_inputs(script, sizeof(script) / sizeof(script[0]), 3);
	assert(saw_max_time && warnings == 0 && starts == 1);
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
	test_blink_half_second_across_midnight();
	test_blink_disabled_and_restored();
	test_invalid_entry_never_starts_or_flashes();
	test_setup_limit_and_preview();
	if(trace) { fclose(trace); trace = NULL; }
	test_render_limits();
	puts("paper_timer_ui: 12 tests passed");
	return 0;
}
