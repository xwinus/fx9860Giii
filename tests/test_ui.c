#include <assert.h>
#include <stdio.h>
#include <gint/display.h>
#include <gint/keyboard.h>
#include "display_spy.h"
#include "screens.h"
#include "ui.h"

int penumbra_main(void);

static const int *script;
static size_t index_next, count;
static int timer_visits, mix_frames;

void screen_paper_timer(void) { timer_visits++; }

void inspect_frame(void)
{
	assert(!frame_has("Temp compensation"));
	if(frame_has("Chem dilution")) {
		mix_frames++;
		assert(frame_has("1+X") && frame_has("ml"));
		if(frame_has("!"))
			assert(!frame_has("Stock") && !frame_has("Water"));
	} else {
		assert(frame_has("MIX") && frame_has("TMR"));
	}
}

key_event_t getkey(void)
{
	assert(index_next < count);
	return (key_event_t){ .key = script[index_next++], .type = KEYEV_DOWN };
}

static void set_script(const int *keys, size_t length)
{
	script = keys;
	count = length;
	index_next = 0;
	timer_visits = mix_frames = 0;
}

#define RUN(keys, fn) do { \
	set_script(keys, sizeof(keys) / sizeof(keys[0])); \
	fn(); \
	assert(index_next == count); \
} while(0)

static void test_menu_shortcuts(void)
{
	const int keys[] = { KEY_F2, KEY_F1, KEY_EXIT, KEY_EXIT };
	RUN(keys, penumbra_main);
	assert(timer_visits == 1 && mix_frames == 1);
}

static void test_menu_wraps(void)
{
	const int keys[] = { KEY_UP, KEY_EXE, KEY_DOWN, KEY_EXE, KEY_EXIT, KEY_EXIT };
	RUN(keys, penumbra_main);
	assert(timer_visits == 1 && mix_frames == 1);
}

static void test_menu_ignores_digits(void)
{
	const int keys[] = { KEY_1, KEY_DEL, KEY_EXIT };
	RUN(keys, penumbra_main);
	assert(timer_visits == 0 && mix_frames == 0);
}

static void test_replace_and_append(void)
{
	ui_intfield field = { .value = 500, .max = 9999 };
	ui_intfield_key(&field, KEY_1);
	assert(field.value == 1);
	ui_intfield_key(&field, KEY_9);
	ui_intfield_key(&field, KEY_EXE);
	assert(field.value == 19);
	ui_intfield_key(&field, KEY_DEL);
	assert(field.value == 1);
}

static void test_field_bounds(void)
{
	ui_intfield field = { .min = 1, .max = 999 };
	ui_intfield_key(&field, KEY_DEL);
	assert(!ui_intfield_valid(&field));
	for(int i = 0; i < 3; i++) ui_intfield_key(&field, KEY_9);
	assert(ui_intfield_valid(&field) && field.value == 999);
}

static void test_excessive_digit_stays_invalid_until_corrected(void)
{
	ui_intfield field = { .value = 600, .max = 5999, .editing = true };
	ui_intfield_key(&field, KEY_0);
	for(int i = 0; i < 50; i++) ui_intfield_key(&field, KEY_3);
	assert(!ui_intfield_valid(&field) && field.value == 6000);
	ui_intfield_key(&field, KEY_DEL);
	assert(ui_intfield_valid(&field) && field.value == 600);
}

static void test_mix_shortcuts_and_retention(void)
{
	const int keys[] = { KEY_F2, KEY_1, KEY_0, KEY_0, KEY_0, KEY_F1, KEY_1, KEY_9, KEY_EXIT };
	RUN(keys, screen_dilution);
	assert(frame_has("19") && frame_has("1000"));
	assert(frame_has("50.0 ml") && frame_has("950.0 ml"));
	const int reopen[] = { KEY_EXIT };
	RUN(reopen, screen_dilution);
	assert(frame_has("19") && frame_has("1000"));
}

static void test_trace_amount_warning(void)
{
	const int keys[] = { KEY_9, KEY_9, KEY_9, KEY_DOWN, KEY_1, KEY_EXIT };
	RUN(keys, screen_dilution);
	assert(frame_has("Stock below 0.1 ml") && !frame_has("0.0 ml"));
}

static void test_invalid_mix_hides_results_and_preserves_saved_values(void)
{
	const int valid[] = { KEY_9, KEY_DOWN, KEY_5, KEY_0, KEY_0, KEY_EXIT };
	RUN(valid, screen_dilution);
	const int keys[] = { KEY_9, KEY_9, KEY_9, KEY_9, KEY_DOWN, KEY_0, KEY_EXIT };
	RUN(keys, screen_dilution);
	assert(frame_has("Use 0-999 parts") && frame_has("Use 1-9999 ml"));
	assert(frame_has("!") && !frame_has("Water"));
	const int reopen[] = { KEY_EXIT };
	RUN(reopen, screen_dilution);
	assert(frame_has("9") && frame_has("500"));
}

int main(void)
{
	test_menu_shortcuts();
	test_menu_wraps();
	test_menu_ignores_digits();
	test_replace_and_append();
	test_field_bounds();
	test_excessive_digit_stays_invalid_until_corrected();
	test_mix_shortcuts_and_retention();
	test_trace_amount_warning();
	test_invalid_mix_hides_results_and_preserves_saved_values();
	puts("menu, input and dilution UI: 9 tests passed");
	return 0;
}
