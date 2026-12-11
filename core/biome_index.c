#include "biome_index.h"

static uint64_t distance(const int *bounds, uint64_t node, const int64_t climate[6],
    unsigned upper_bias)
{
    uint64_t sum = 0;
    for (unsigned i = 0; i < 6; ++i, node >>= 8) {
        const int *pair = bounds + 2*(node & 255);
        int64_t q = climate[i];
        uint64_t d = q < pair[0] ? pair[0] - q
            : q >= pair[1] ? q - pair[1] + upper_bias : 0;
        sum += d*d;
    }
    return sum;
}

int mb_index_biome(const MbBiomeIndex *index, const int64_t climate[6], int *cursor)
{
    const uint64_t *nodes = index->nodes;
    const int *bounds = index->bounds;
    unsigned upper = index->intervals == MB_INTERVAL_HALF_OPEN;
    int best = cursor ? *cursor : -1;
    uint64_t best_dist = best < 0 ? UINT64_MAX : distance(bounds, nodes[best], climate, upper);
    for (unsigned i = 0; i < index->count && best_dist != 0;) {
        uint64_t node = nodes[i];
        unsigned end_or_leaf = node >> 48;
        int is_leaf = end_or_leaf >= 0xff00;
        uint64_t d = distance(bounds, node, climate, upper);
        if (is_leaf && d < best_dist) { best = (int)i; best_dist = d; }
        i = !is_leaf && d >= best_dist ? end_or_leaf : i + 1;
    }
    if (cursor) *cursor = best;
    return best < 0 ? -1 : (nodes[best] >> 48) & 255;
}

int mb_index_has(const MbBiomeIndex *index, int biome)
{
    if (biome < 0 || biome > 255) return 0;
    for (unsigned i = 0; i < index->count; ++i)
        if ((index->nodes[i] >> 48) == (unsigned)(0xff00 | biome)) return 1;
    return 0;
}
