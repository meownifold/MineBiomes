/* FP32 kernel from cubiomes-p 3df0e9f, with FP64 coordinates/frequencies. */
#include "generation.h"
#include "cubiomes_profile.h"
#include <math.h>

static float lerp_float(float t, float a, float b)
{
    return a + t * (b - a);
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
double mb_noise_26_3(const DoublePerlinNoise *noise, double x, double y, double z)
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

void mb_prepare_seed(Generator *g, int backend, uint64_t seed, int large)
{
    setupGenerator(g, backend, large);
    applySeed(g, DIM_OVERWORLD, seed);
}

int mb_override_noise(Generator *g, const int *channels, const int *first_octaves,
    const int *lengths, const double *amplitudes, const uint64_t *salts, int count,
    PerlinNoise *storage)
{
    unsigned used_channels = 0;
    Xoroshiro world_rng;
    xSetSeed(&world_rng, g->seed);
    uint64_t world_lo = xNextLong(&world_rng);
    uint64_t world_hi = xNextLong(&world_rng);
    for (int i = 0; i < count; i++) {
        int channel = channels[i], first = first_octaves[i], len = lengths[i];
        if (channel < 0 || channel >= NP_MAX || (used_channels & (1u << channel)) ||
            first < -16 || first > 0 || len < 1 || len > 16)
            return CV_INVALID;
        used_channels |= 1u << channel;
        const double *amp = amplitudes + 16*i;
        int active = 0;
        for (int j = 0; j < len; j++) {
            if (!(amp[j] >= 0 && amp[j] <= 16))
                return CV_INVALID;
            if (amp[j] != 0) {
                if (first + j > 0)
                    return CV_INVALID;
                active++;
            }
        }
        if (!active)
            return CV_INVALID;
        Xoroshiro channel_rng = {world_lo ^ salts[2*i], world_hi ^ salts[2*i+1]};
        xDoublePerlinInit(&g->bn.climate[channel], &channel_rng, storage + 32*i, amp, first, len, -1);
    }
    return CV_OK;
}
