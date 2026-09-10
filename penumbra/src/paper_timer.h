#ifndef PENUMBRA_PAPER_TIMER_H
#define PENUMBRA_PAPER_TIMER_H

#include <stdbool.h>
#include <stdint.h>

#define PAPER_STAGES 4
#define PAPER_MAX_SECONDS 5999
#define PAPER_TICKS_PER_SECOND 128u
#define PAPER_TICKS_PER_DAY (86400u * PAPER_TICKS_PER_SECOND)

typedef enum {
	PAPER_READY,
	PAPER_RUNNING,
	PAPER_PAUSED,
	PAPER_WAITING,
	PAPER_FINISHED,
} paper_timer_status;

typedef struct {
	int seconds[PAPER_STAGES];
	int stage;
	uint32_t remaining_ticks;
	uint32_t last_tick;
	paper_timer_status status;
} paper_timer;

/* Times are seconds; now is gint rtc_ticks(), wrapping at midnight. */
bool paper_timer_init(paper_timer *timer, const int seconds[PAPER_STAGES],
	uint32_t now);
void paper_timer_update(paper_timer *timer, uint32_t now);
/* Start or advance a bath (including running/paused); finish the final bath.
 * A separate advance from FINISHED starts another print. */
bool paper_timer_advance(paper_timer *timer, uint32_t now);
bool paper_timer_pause(paper_timer *timer, uint32_t now);
int paper_timer_seconds(const paper_timer *timer);

#endif
