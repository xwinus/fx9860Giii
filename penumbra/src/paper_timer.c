#include "paper_timer.h"

bool paper_timer_init(paper_timer *timer, const int seconds[PAPER_STAGES],
	uint32_t now)
{
	if(!timer || !seconds || now >= PAPER_TICKS_PER_DAY)
		return false;
	for(int i = 0; i < PAPER_STAGES; i++) {
		if(seconds[i] < 1 || seconds[i] > PAPER_MAX_SECONDS)
			return false;
	}
	*timer = (paper_timer){ .status = PAPER_READY, .last_tick = now };
	for(int i = 0; i < PAPER_STAGES; i++)
		timer->seconds[i] = seconds[i];
	timer->remaining_ticks = seconds[0] * PAPER_TICKS_PER_SECOND;
	return true;
}

void paper_timer_update(paper_timer *timer, uint32_t now)
{
	if(!timer || now >= PAPER_TICKS_PER_DAY)
		return;
	uint32_t elapsed = (now + PAPER_TICKS_PER_DAY - timer->last_tick)
		% PAPER_TICKS_PER_DAY;
	timer->last_tick = now;
	if(timer->status != PAPER_RUNNING)
		return;
	if(elapsed >= timer->remaining_ticks) {
		timer->remaining_ticks = 0;
		timer->status = timer->stage == PAPER_STAGES - 1
			? PAPER_FINISHED : PAPER_WAITING;
	} else {
		timer->remaining_ticks -= elapsed;
	}
}

bool paper_timer_advance(paper_timer *timer, uint32_t now)
{
	if(!timer || now >= PAPER_TICKS_PER_DAY)
		return false;
	paper_timer_status previous_status = timer->status;
	paper_timer_update(timer, now);
	/* A press that finishes the final bath must not also start another print,
	 * even when the clock crosses zero while handling that press. */
	switch(previous_status) {
		case PAPER_RUNNING:
		case PAPER_PAUSED:
		case PAPER_WAITING:
			if(timer->stage == PAPER_STAGES - 1) {
				timer->remaining_ticks = 0;
				timer->status = PAPER_FINISHED;
				return true;
			}
			timer->stage++;
			break;
		case PAPER_FINISHED:
			timer->stage = 0;
			break;
		case PAPER_READY:
			break;
		default:
			return false;
	}
	timer->remaining_ticks = timer->seconds[timer->stage]
		* PAPER_TICKS_PER_SECOND;
	timer->status = PAPER_RUNNING;
	return true;
}

bool paper_timer_pause(paper_timer *timer, uint32_t now)
{
	if(!timer || now >= PAPER_TICKS_PER_DAY)
		return false;
	paper_timer_update(timer, now);
	if(timer->status == PAPER_RUNNING)
		timer->status = PAPER_PAUSED;
	else if(timer->status == PAPER_PAUSED)
		timer->status = PAPER_RUNNING;
	else
		return false;
	return true;
}

int paper_timer_seconds(const paper_timer *timer)
{
	/* Round up so 00:00 only appears once the full duration has elapsed. */
	return (timer->remaining_ticks + PAPER_TICKS_PER_SECOND - 1)
		/ PAPER_TICKS_PER_SECOND;
}
