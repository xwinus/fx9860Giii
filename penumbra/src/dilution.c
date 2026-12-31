#include "dilution.h"

bool dilution_calculate(int water_parts, int total_ml, dilution_result *result)
{
	if(!result || water_parts < 0 || water_parts > DILUTION_MAX_PARTS
		|| total_ml < 1 || total_ml > DILUTION_MAX_ML)
		return false;

	/* Round once so the displayed amounts always sum to the target. */
	int parts = 1 + water_parts;
	int total_tenths = total_ml * 10;
	result->stock_tenths = (total_tenths + parts / 2) / parts;
	result->water_tenths = total_tenths - result->stock_tenths;
	return true;
}
