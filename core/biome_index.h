#pragma once
#include <stdint.h>

typedef enum {
    MB_INTERVAL_CLOSED,
    MB_INTERVAL_HALF_OPEN
} MbIntervalRule;

/* Low 48 bits: indices of six (lo, hi) pairs. In the high 16 bits, leaf
 * 0xffXX holds a biome ID; a branch holds its exclusive preorder end.
 * Traversal and the optional previous-leaf cursor preserve vanilla ties. */
typedef struct {
    const int *bounds;
    const uint64_t *nodes;
    unsigned count;
    MbIntervalRule intervals;
} MbBiomeIndex;

int mb_index_biome(const MbBiomeIndex *index, const int64_t climate[6], int *cursor);
int mb_index_has(const MbBiomeIndex *index, int biome);
