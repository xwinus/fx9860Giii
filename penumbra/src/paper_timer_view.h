#ifndef PENUMBRA_PAPER_TIMER_VIEW_H
#define PENUMBRA_PAPER_TIMER_VIEW_H

#include "paper_timer.h"
#include "ui.h"

extern const char *const paper_stage_names[PAPER_STAGES];
void paper_setup_draw(const ui_intfield fields[PAPER_STAGES], int selected,
	bool blink, bool invalid);
void paper_timer_draw(const paper_timer *timer, bool flash);

#endif
