#ifndef MB_CLIMATE_SAMPLE_H
#define MB_CLIMATE_SAMPLE_H

/* Private exact climate arithmetic. This header is also compiled with
 * Cubitect's unchanged public BiomeNoise layout in the drop-in build. */
#include "biomenoise.h"
#include <math.h>
#include <stddef.h>

typedef double MbSharedNoiseKernel(const DoublePerlinNoise *, double, double, double);

static float lerp_float(float t, float a, float b)
{
    return a + t * (b - a);
}

static float sample_spline(const Spline *spline, const float inputs[4])
{
    if (spline->len == 1)
        return ((const FixSpline *)spline)->val;
    float value = inputs[spline->typ];
    int right = 0;
    while (right < spline->len && value >= spline->loc[right])
        ++right;
    if (!right || right == spline->len) {
        int edge = right ? right - 1 : 0;
        return sample_spline(spline->val[edge], inputs)
            + spline->der[edge] * (value - spline->loc[edge]);
    }
    int left = right - 1;
    float width = spline->loc[right] - spline->loc[left];
    float t = (value - spline->loc[left]) / width;
    float a = sample_spline(spline->val[left], inputs);
    float b = sample_spline(spline->val[right], inputs);
    float delta = b - a;
    float enter = spline->der[left] * width - delta;
    float leave = -spline->der[right] * width + delta;
    return lerp_float(t, a, b) + t * (1.0F - t) * lerp_float(t, enter, leave);
}

static int64_t quantize(double value)
{
    return (int64_t)((float)value * 10000.0F);
}

typedef enum { MB_DEPTH_F64, MB_DEPTH_1182, MB_DEPTH_263 } MbDepthArithmetic;

static void sample_modern(const BiomeNoise *noise, MbSharedNoiseKernel *sample, MbDepthArithmetic arithmetic,
    int x, int y, int z, int shifted, int layer, int64_t values[6])
{
    double px = x, pz = z;
    if (shifted) {
        px += sample(&noise->climate[NP_SHIFT], x, 0, z) * 4.0;
        pz += sample(&noise->climate[NP_SHIFT], z, x, 0) * 4.0;
    }
    if (layer && layer != NP_DEPTH + 1) {
        values[layer - 1] = quantize(sample(&noise->climate[layer - 1], px, 0, pz));
        return;
    }

    double continentalness = sample(&noise->climate[NP_CONTINENTALNESS], px, 0, pz);
    double erosion = sample(&noise->climate[NP_EROSION], px, 0, pz);
    double ridges = sample(&noise->climate[NP_WEIRDNESS], px, 0, pz);
    float folded = arithmetic != MB_DEPTH_F64
        ? -3.0F * (fabsf(fabsf((float)ridges) - 0.6666667F) - 0.33333334F)
        : (float)(-3.0 * (fabs(fabs(ridges) - 0.6666666666666666) - 0.3333333333333333));
    float inputs[] = {(float)continentalness, (float)erosion, folded, (float)ridges};
    float spline = sample_spline(noise->sp, inputs);
    int bounded_y = y < -16 ? -64 : y > 80 ? 320 : 4 * y;
    double depth;
    if (arithmetic == MB_DEPTH_263) {
        float gradient_y = 1.5F - ((bounded_y + 64) / 384.0F) * 3.0F;
        depth = gradient_y + (spline - 0.50375F);
    } else {
        double gradient_y = 1.5 - ((bounded_y + 64) / 384.0) * 3.0;
        /* In 1.18.2 the offset is rounded before promotion into the
         * still-double Y gradient. Later FP64 density graphs don't do that. */
        double offset = arithmetic == MB_DEPTH_1182
            ? (double)(spline - 0.50375F) : (double)spline - 0.5037500262260437;
        depth = gradient_y + offset;
    }
    values[NP_DEPTH] = quantize(depth);
    if (layer)
        return;
    values[NP_TEMPERATURE] = quantize(sample(&noise->climate[NP_TEMPERATURE], px, 0, pz));
    values[NP_HUMIDITY] = quantize(sample(&noise->climate[NP_HUMIDITY], px, 0, pz));
    values[NP_CONTINENTALNESS] = quantize(continentalness);
    values[NP_EROSION] = quantize(erosion);
    values[NP_WEIRDNESS] = quantize(ridges);
}

#endif
