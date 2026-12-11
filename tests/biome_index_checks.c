#include "biome_index.h"
#include <stddef.h>

#define R(i) ((uint64_t)(i) | UINT64_C(0x040404040400))
#define BRANCH(end,box) (((uint64_t)(end) << 48) | R(box))
#define LEAF(id,box) BRANCH(0xff00 | (id),box)

int main(void)
{
    /* X pair gets its own slot; other axes use [-8,8]. */
    const int params[] = {-2,2,-2,0,0,2,1,2,-8,8,0,0};
    const uint64_t edges[] = {BRANCH(3,0), LEAF(7,1), LEAF(14,2)};
    const int64_t zero[6] = {0};
    const MbBiomeIndex closed = {params, edges, 3, MB_INTERVAL_CLOSED};
    const MbBiomeIndex upper = {params, edges, 3, MB_INTERVAL_HALF_OPEN};
    if (mb_index_biome(&closed, zero, NULL) != 7 || mb_index_biome(&upper, zero, NULL) != 14) return 1;
    const uint64_t tied[] = {BRANCH(3,0), LEAF(7,1), LEAF(14,3)};
    const MbBiomeIndex ties = {params, tied, 3, MB_INTERVAL_HALF_OPEN};
    const int64_t right[6] = {2}, left[6] = {-2};
    int cursor = -1;
    if (mb_index_biome(&ties, zero, NULL) != 7) return 2;
    if (mb_index_biome(&ties, right, &cursor) != 14 || mb_index_biome(&ties, zero, &cursor) != 14) return 3;
    if (mb_index_biome(&ties, left, &cursor) != 7 || mb_index_biome(&ties, zero, &cursor) != 7) return 4;
    const uint64_t singleton[] = {BRANCH(3,0), LEAF(7,5), LEAF(14,2)};
    const MbBiomeIndex half_singleton = {params, singleton, 3, MB_INTERVAL_HALF_OPEN};
    if (mb_index_biome(&half_singleton, zero, NULL) != 14) return 5;
    return 0;
}
