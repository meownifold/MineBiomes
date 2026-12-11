#pragma once
#include "sampling.h"
#include "judgment.h"

typedef struct {
    MbClimateKernel *sample;
    MbJudge judge;
} MbModernPlan;

int mb_modern_at(const MbModernPlan *plan, const Generator *g, int x, int y, int z);
int mb_modern_map(const MbModernPlan *plan, const Generator *g, Range r, int layer, int *ids);
