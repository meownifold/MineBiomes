#pragma once

#include "generation.h"

/* World-independent typed climate output: temperature, humidity,
 * continentalness, erosion, depth, and weirdness in integer 1/10000 units. */
typedef void MbClimateKernel(const BiomeNoise *, int x, int y, int z,
    int shifted, int layer, int64_t climate[6]);

MbClimateKernel mb_sample_unclamped;
MbClimateKernel mb_sample_fp64;
MbClimateKernel mb_sample_1182;
MbClimateKernel mb_sample_26_3;
