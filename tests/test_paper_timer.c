#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include "paper_timer.h"

static paper_timer make_timer(uint32_t now)
{
	int durations[] = {120, 30, 60, 60};
	paper_timer timer;
	assert(paper_timer_init(&timer, durations, now));
	return timer;
}

static void test_expected_countdown(void)
{
	paper_timer timer = make_timer(100);
	assert(timer.status == PAPER_READY);
	assert(paper_timer_seconds(&timer) == 120);
	paper_timer_update(&timer, 200);
	assert(paper_timer_seconds(&timer) == 120);
	assert(paper_timer_advance(&timer, 300));
	paper_timer_update(&timer, 300 + 128);
	assert(paper_timer_seconds(&timer) == 119);
	paper_timer_update(&timer, 300 + 120 * 128);
	assert(timer.status == PAPER_WAITING);
	assert(paper_timer_seconds(&timer) == 0);
}

static void test_full_sequence_and_repeat(void)
{
	paper_timer timer = make_timer(0);
	uint32_t now = 0;
	for(int stage = 0; stage < PAPER_STAGES; stage++) {
		assert(paper_timer_advance(&timer, now));
		assert(timer.stage == stage);
		assert(paper_timer_seconds(&timer) == timer.seconds[stage]);
		now += timer.seconds[stage] * 128;
		paper_timer_update(&timer, now);
		assert(timer.status == (stage == 3 ? PAPER_FINISHED : PAPER_WAITING));
		now += 20 * 128;
		paper_timer_update(&timer, now);
		assert(timer.stage == stage);
		assert(paper_timer_seconds(&timer) == 0);
	}
	assert(paper_timer_advance(&timer, now));
	assert(timer.stage == 0 && timer.status == PAPER_RUNNING);
	assert(paper_timer_seconds(&timer) == 120);
}

static void test_midnight_wrap(void)
{
	uint32_t start = PAPER_TICKS_PER_DAY - 64;
	paper_timer timer = make_timer(start);
	assert(paper_timer_advance(&timer, start));
	paper_timer_update(&timer, 64);
	assert(paper_timer_seconds(&timer) == 119);
	paper_timer_update(&timer, 120 * 128 - 64);
	assert(timer.status == PAPER_WAITING);
}

static void test_delayed_redraw_does_not_drift(void)
{
	paper_timer timer = make_timer(17);
	assert(paper_timer_advance(&timer, 17));
	paper_timer_update(&timer, 18);
	assert(paper_timer_seconds(&timer) == 120);
	paper_timer_update(&timer, 17 + 57 * 128 + 93);
	assert(paper_timer_seconds(&timer) == 63);
	paper_timer_update(&timer, 17 + 120 * 128 - 1);
	assert(paper_timer_seconds(&timer) == 1);
	assert(timer.status == PAPER_RUNNING);
	paper_timer_update(&timer, 17 + 120 * 128);
	assert(paper_timer_seconds(&timer) == 0);
}

static void test_pause_preserves_fractional_seconds(void)
{
	paper_timer timer = make_timer(0);
	assert(paper_timer_advance(&timer, 0));
	assert(paper_timer_pause(&timer, 64));
	assert(timer.status == PAPER_PAUSED);
	uint32_t remaining = timer.remaining_ticks;
	paper_timer_update(&timer, 10000);
	assert(timer.remaining_ticks == remaining);
	assert(paper_timer_pause(&timer, 20000));
	assert(timer.status == PAPER_RUNNING);
	paper_timer_update(&timer, 20064);
	assert(paper_timer_seconds(&timer) == 119);
}

static void test_invalid_durations(void)
{
	paper_timer timer = make_timer(0);
	int durations[] = {120, 30, 60, 60};
	int invalid[] = {0, -1, PAPER_MAX_SECONDS + 1, 2147483647};
	for(int stage = 0; stage < PAPER_STAGES; stage++) {
		int saved = durations[stage];
		for(unsigned i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
			durations[stage] = invalid[i];
			assert(!paper_timer_init(&timer, durations, 0));
			assert(timer.seconds[stage] == saved);
		}
		durations[stage] = saved;
	}
	assert(!paper_timer_init(NULL, durations, 0));
	assert(!paper_timer_init(&timer, NULL, 0));
}

static void test_duration_limits(void)
{
	int durations[] = {1, PAPER_MAX_SECONDS, 1, 1};
	paper_timer timer;
	assert(paper_timer_init(&timer, durations, 0));
	assert(paper_timer_advance(&timer, 0));
	paper_timer_update(&timer, 127);
	assert(paper_timer_seconds(&timer) == 1);
	paper_timer_update(&timer, 128);
	assert(timer.status == PAPER_WAITING);
	assert(paper_timer_advance(&timer, 128));
	assert(paper_timer_seconds(&timer) == 5999);
	paper_timer_update(&timer, 128 + 5999 * 128);
	assert(timer.status == PAPER_WAITING);
}

static void test_pause_after_expiry(void)
{
	paper_timer timer = make_timer(0);
	assert(!paper_timer_pause(&timer, 0));
	assert(paper_timer_advance(&timer, 0));
	assert(paper_timer_pause(&timer, 128));
	assert(timer.status == PAPER_PAUSED);
	assert(paper_timer_pause(&timer, 256));
	assert(!paper_timer_pause(&timer, 121 * 128));
	assert(timer.status == PAPER_WAITING);
}

static void test_advance_running_bath(void)
{
	paper_timer timer = make_timer(0);
	assert(paper_timer_advance(&timer, 0));
	assert(paper_timer_advance(&timer, 10 * 128));
	assert(timer.stage == 1 && timer.status == PAPER_RUNNING);
	assert(paper_timer_seconds(&timer) == 30);
	paper_timer_update(&timer, 11 * 128);
	assert(paper_timer_seconds(&timer) == 29);
}

static void test_advance_paused_bath_starts_next(void)
{
	paper_timer timer = make_timer(0);
	assert(paper_timer_advance(&timer, 0));
	assert(paper_timer_pause(&timer, 64));
	assert(paper_timer_advance(&timer, 100 * 128));
	assert(timer.stage == 1 && timer.status == PAPER_RUNNING);
	assert(paper_timer_seconds(&timer) == 30);
	paper_timer_update(&timer, 101 * 128);
	assert(paper_timer_seconds(&timer) == 29);
}

static void test_finish_final_bath_without_restarting(void)
{
	/* Early, exactly at zero, after zero, and paused. */
	const uint32_t elapsed[] = {128, 60 * 128, 61 * 128, 128};
	for(int i = 0; i < 4; i++) {
		paper_timer timer = make_timer(0);
		for(int stage = 0; stage < PAPER_STAGES; stage++)
			assert(paper_timer_advance(&timer, 0));
		if(i == 3) assert(paper_timer_pause(&timer, 0));
		assert(paper_timer_advance(&timer, elapsed[i]));
		assert(timer.stage == 3 && timer.status == PAPER_FINISHED);
		assert(paper_timer_seconds(&timer) == 0);
		assert(paper_timer_advance(&timer, elapsed[i] + 128));
		assert(timer.stage == 0 && timer.status == PAPER_RUNNING);
		assert(paper_timer_seconds(&timer) == 120);
	}
}

static void test_invalid_clock_samples(void)
{
	paper_timer timer = make_timer(0);
	int durations[] = {1, 1, 1, 1};
	assert(!paper_timer_init(&timer, durations, PAPER_TICKS_PER_DAY));
	assert(!paper_timer_advance(&timer, UINT32_MAX));
	assert(paper_timer_advance(&timer, 0));
	assert(!paper_timer_advance(&timer, PAPER_TICKS_PER_DAY));
	assert(timer.stage == 0 && timer.status == PAPER_RUNNING);
	assert(!paper_timer_pause(&timer, PAPER_TICKS_PER_DAY));
	paper_timer_update(&timer, UINT32_MAX);
	assert(timer.last_tick == 0);
	assert(paper_timer_seconds(&timer) == 120);
	assert(!paper_timer_advance(NULL, 0));
	assert(!paper_timer_pause(NULL, 0));
	paper_timer_update(NULL, 0);
}

static void test_long_delay_stops_at_current_bath(void)
{
	paper_timer timer = make_timer(0);
	assert(paper_timer_advance(&timer, 0));
	paper_timer_update(&timer, 3600 * 128);
	assert(timer.status == PAPER_WAITING && timer.stage == 0);
	assert(paper_timer_advance(&timer, 7200 * 128));
	assert(timer.stage == 1 && paper_timer_seconds(&timer) == 30);
}

int main(void)
{
	test_expected_countdown();
	test_full_sequence_and_repeat();
	test_midnight_wrap();
	test_delayed_redraw_does_not_drift();
	test_pause_preserves_fractional_seconds();
	test_invalid_durations();
	test_duration_limits();
	test_pause_after_expiry();
	test_advance_running_bath();
	test_advance_paused_bath_starts_next();
	test_finish_final_bath_without_restarting();
	test_invalid_clock_samples();
	test_long_delay_stops_at_current_bath();
	puts("paper_timer: 13 tests passed");
	return 0;
}
