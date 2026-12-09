#include "climate_sampler.h"
#include "cubiomes_profile.h"

#include <math.h>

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

static float fade(float t)
{
    return t * t * t * (t * (t * 6.0F - 15.0F) + 10.0F);
}

static float gradient(unsigned index, float x, float y, float z)
{
    static const int axes[16][3] = {
        {1,1,0}, {-1,1,0}, {1,-1,0}, {-1,-1,0},
        {1,0,1}, {-1,0,1}, {1,0,-1}, {-1,0,-1},
        {0,1,1}, {0,-1,1}, {0,1,-1}, {0,-1,-1},
        {1,1,0}, {0,-1,1}, {-1,1,0}, {0,-1,-1}
    };
    const int *a = axes[index & 15];
    return a[0] * x + a[1] * y + a[2] * z;
}

static float perlin_float(const PerlinNoise *noise, double x, double y, double z)
{
    x += noise->a;
    y += noise->b;
    z += noise->c;
    int ix = (int)floor(x), iy = (int)floor(y), iz = (int)floor(z);
    float dx = (float)(x - ix), dy = (float)(y - iy), dz = (float)(z - iz);
    const uint8_t *perm = noise->d;
    unsigned a = perm[ix & 255], b = perm[(ix + 1) & 255];
    unsigned aa = perm[(a + iy) & 255], ab = perm[(a + iy + 1) & 255];
    unsigned ba = perm[(b + iy) & 255], bb = perm[(b + iy + 1) & 255];
    float blend_x = fade(dx), blend_y = fade(dy), blend_z = fade(dz);
    float low0 = lerp_float(blend_x, gradient(perm[(aa + iz) & 255], dx, dy, dz),
        gradient(perm[(ba + iz) & 255], dx - 1.0F, dy, dz));
    float low1 = lerp_float(blend_x, gradient(perm[(ab + iz) & 255], dx, dy - 1.0F, dz),
        gradient(perm[(bb + iz) & 255], dx - 1.0F, dy - 1.0F, dz));
    float high0 = lerp_float(blend_x, gradient(perm[(aa + iz + 1) & 255], dx, dy, dz - 1.0F),
        gradient(perm[(ba + iz + 1) & 255], dx - 1.0F, dy, dz - 1.0F));
    float high1 = lerp_float(blend_x, gradient(perm[(ab + iz + 1) & 255], dx, dy - 1.0F, dz - 1.0F),
        gradient(perm[(bb + iz + 1) & 255], dx - 1.0F, dy - 1.0F, dz - 1.0F));
    return lerp_float(blend_z, lerp_float(blend_y, low0, low1), lerp_float(blend_y, high0, high1));
}

/* 26.3 accumulates the two Perlin layers of each octave before moving to
 * the next octave. Coordinates and frequencies still use doubles. */
static double sample_stack(const DoublePerlinNoise *noise, double x, double y, double z)
{
    float result = 0;
    for (int i = 0; i < noise->octA.octcnt; ++i) {
        const PerlinNoise *a = noise->octA.octaves + i;
        const PerlinNoise *b = noise->octB.octaves + i;
        float amplitude = (float)(a->amplitude * noise->amplitude);
        double frequency = a->lacunarity;
        result += amplitude * perlin_float(a, x * frequency, y * frequency, z * frequency);
        frequency *= 337.0 / 331.0;
        result += amplitude * perlin_float(b, x * frequency, y * frequency, z * frequency);
    }
    return result;
}

static int64_t quantize(double value)
{
    return (int64_t)((float)value * 10000.0F);
}

void cv_sample_climate(const BiomeNoise *noise, int sampling, int x, int y, int z,
    int shifted, int layer, int64_t values[6])
{
    int fp32 = sampling == CV_CLIMATE_26_3;
    double (*sample)(const DoublePerlinNoise *, double, double, double) =
        fp32 ? sample_stack : sampleDoublePerlin;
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
    float folded = fp32
        ? -3.0F * (fabsf(fabsf((float)ridges) - 0.6666667F) - 0.33333334F)
        : (float)(-3.0 * (fabs(fabs(ridges) - 0.6666666666666666) - 0.3333333333333333));
    float inputs[] = {(float)continentalness, (float)erosion, folded, (float)ridges};
    float spline = sample_spline(noise->sp, inputs);
    int bounded_y = y < -16 ? -64 : y > 80 ? 320 : 4 * y;
    double depth;
    if (fp32) {
        float gradient_y = 1.5F - ((bounded_y + 64) / 384.0F) * 3.0F;
        depth = gradient_y + (spline - 0.50375F);
    } else {
        double gradient_y = 1.5 - ((bounded_y + 64) / 384.0) * 3.0;
        depth = gradient_y + ((double)spline - 0.5037500262260437);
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
