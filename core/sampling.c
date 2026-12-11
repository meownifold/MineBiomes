/* Climate assembly and quantization from cubiomes-p 3df0e9f. */
#include "sampling.h"

#include <math.h>
#include <stddef.h>

#include "climate_sample.h"

void mb_sample_26_3(const BiomeNoise *noise, int x, int y, int z,
    int shifted, int layer, int64_t values[6])
{
    sample_modern(noise, mb_noise_26_3, MB_DEPTH_263, x, y, z, shifted, layer, values);
}

void mb_sample_fp64(const BiomeNoise *noise, int x, int y, int z,
    int shifted, int layer, int64_t values[6])
{
    sample_modern(noise, sampleDoublePerlin, MB_DEPTH_F64, x, y, z, shifted, layer, values);
}

void mb_sample_1182(const BiomeNoise *noise, int x, int y, int z,
    int shifted, int layer, int64_t values[6])
{
    sample_modern(noise, sampleDoublePerlin, MB_DEPTH_1182, x, y, z, shifted, layer, values);
}

/* 1.18/1.18.1 retain the pre-clamp vendor behavior. Do not apply the
 * 1.18.2+ height window or the 26.3 arithmetic to them. */
void mb_sample_unclamped(const BiomeNoise *noise, int x, int y, int z,
    int shifted, int layer, int64_t values[6])
{
    (void)layer;
    sampleBiomeNoise(noise, values, x, y, z, NULL,
        SAMPLE_NO_BIOME | (shifted ? 0 : SAMPLE_NO_SHIFT));
}
