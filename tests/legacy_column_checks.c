#include "cubiomes_profile.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { W = 17, H = 21, N = W*H };

static int tile(int release, uint64_t seed, int x, int y, int z, int w, int h, int *ids)
{
    return cv_biomes(release, seed, 0, 0, 1, x, z, y, w, h, ids, w*h) == 0;
}

int main(void)
{
    const int v = mb_release_id("1.17.1");
    if (v <= 0) return 1;
    /* From fresh Mojang 1.17.1 server JAR checks; test both clipped corner
     * and dense path on a real equal-integer-distance witness. */
    const uint64_t tie_seed = (uint64_t)INT64_C(-2492997386863441599);
    if (cv_biome_at(v, tie_seed, 0, 0, -98915, 0, 131428) != 45 ||
        cv_biome_at(v, 8675309, 0, 0, -988, 0, -1536) != 3)
        return 2;
    int tie_tile[25];
    if (!tile(v, tie_seed, -98917, -24, 131426, 5, 5, tie_tile) || tie_tile[12] != 45)
        return 3;
    /* Signed offsets cover all sixteen clipping residues. Y is ignored and
     * splitting a mixed plane vertically/horizontally must not change IDs. */
    int a[N], high[N], strip[H], line[W];
    for (int j = 0; j < 4; ++j)
        for (int k = 0; k < 4; ++k) {
            int x = -996+k, z = -1544+j;
            if (!tile(v, 8675309, x, 0, z, W, H, a) ||
                !tile(v, 8675309, x, 255, z, W, H, high) || memcmp(a, high, sizeof(a)))
                return 4;
            for (int col = 0; col < W; ++col) {
                if (!tile(v, 8675309, x+col, -64, z, 1, H, strip)) return 5;
                for (int row = 0; row < H; ++row)
                    if (strip[row] != a[row*W+col]) return 6;
            }
            for (int row = 0; row < H; ++row) {
                if (!tile(v, 8675309, x, 1, z+row, W, 1, line)) return 7;
                if (memcmp(a+row*W, line, sizeof(line))) return 8;
            }
        }
    puts("Legacy column tie, clipping, and constant Y validated");
    return 0;
}
