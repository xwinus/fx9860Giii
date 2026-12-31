#include <assert.h>
#include <stdio.h>
#include "dilution.h"

static void test_standard_mix(void)
{
	dilution_result mix;
	assert(dilution_calculate(9, 500, &mix));
	assert(mix.stock_tenths == 500 && mix.water_tenths == 4500);
	assert(dilution_calculate(19, 1000, &mix));
	assert(mix.stock_tenths == 500 && mix.water_tenths == 9500);
}

static void test_rounding(void)
{
	dilution_result mix;
	assert(dilution_calculate(3, 1, &mix));
	assert(mix.stock_tenths == 3 && mix.water_tenths == 7);
	for(int parts = 0; parts <= DILUTION_MAX_PARTS; parts++) {
		assert(dilution_calculate(parts, 9876, &mix));
		assert(mix.stock_tenths + mix.water_tenths == 98760);
	}
}

static void test_limits(void)
{
	dilution_result mix;
	assert(dilution_calculate(0, 9999, &mix));
	assert(mix.stock_tenths == 99990 && mix.water_tenths == 0);
	assert(dilution_calculate(999, 1, &mix));
	assert(mix.stock_tenths == 0 && mix.water_tenths == 10);
}

static void test_invalid_arguments(void)
{
	dilution_result mix = {1, 2};
	assert(!dilution_calculate(-1, 500, &mix));
	assert(!dilution_calculate(1000, 500, &mix));
	assert(!dilution_calculate(1, 0, &mix));
	assert(!dilution_calculate(1, 10000, &mix));
	assert(!dilution_calculate(1, 500, NULL));
	assert(mix.stock_tenths == 1 && mix.water_tenths == 2);
}

int main(void)
{
	test_standard_mix();
	test_rounding();
	test_limits();
	test_invalid_arguments();
	puts("dilution: 4 tests passed");
	return 0;
}
