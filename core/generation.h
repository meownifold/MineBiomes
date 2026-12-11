#pragma once

#include "generator.h"

typedef double MbNoiseKernel(const DoublePerlinNoise *, double, double, double);
MbNoiseKernel mb_noise_26_3;
void mb_prepare_seed(Generator *g, int backend, uint64_t seed, int large);
int mb_override_noise(Generator *g, const int *channels, const int *first_octaves,
    const int *lengths, const double *amplitudes, const uint64_t *salts, int count,
    PerlinNoise *storage);
