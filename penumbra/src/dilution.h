#ifndef PENUMBRA_DILUTION_H
#define PENUMBRA_DILUTION_H

#include <stdbool.h>

#define DILUTION_MAX_PARTS 999
#define DILUTION_MAX_ML 9999

typedef struct {
	int stock_tenths;
	int water_tenths;
} dilution_result;

bool dilution_calculate(int water_parts, int total_ml, dilution_result *result);

#endif
