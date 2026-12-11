#include "generation.h"
#include "sampling.h"
#include "biomenoise.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    /* JAR 26.3 cold witness at seed 293, quart (2282,5,-2839).
     * Three raw Perlin stacks from separate official sampler probes. */
    Generator g;
    mb_prepare_seed(&g, MC_26_3, 293, 0);
    const int x=2282, y=5, z=-2839;
    const DoublePerlinNoise *n = g.bn.climate;
    double px = x + 4.0 * mb_noise_26_3(&n[NP_SHIFT], x, 0, z);
    double pz = z + 4.0 * mb_noise_26_3(&n[NP_SHIFT], z, x, 0);
    double c=mb_noise_26_3(&n[NP_CONTINENTALNESS], px, 0, pz);
    double e=mb_noise_26_3(&n[NP_EROSION], px, 0, pz);
    double w=mb_noise_26_3(&n[NP_WEIRDNESS], px, 0, pz);
    if (c != 0x1.ccfc8cp-2 || e != 0x1.3597aep-2 || w != -0x1.c6a9c2p-3) {
        fprintf(stderr, "Raw stack mismatch: %a %a %a\n", c, e, w);
        return 1;
    }
    int64_t q[6], expected[] = {2268,-231,4501,3023,3499,-2220};
    mb_sample_26_3(&g.bn, x, y, z, 1, 0, q);
    if (memcmp(q, expected, sizeof q)) return 2;
    return 0;
}
