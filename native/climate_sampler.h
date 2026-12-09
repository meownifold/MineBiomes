#pragma once

#include "biomenoise.h"

/* The octave seeds and channel definitions are supplied by the pinned
 * generator, including any overrides already applied to its noise state. */
void cv_sample_climate(const BiomeNoise *noise, int sampling, int x, int y, int z,
    int shifted, int layer, int64_t values[6]);
