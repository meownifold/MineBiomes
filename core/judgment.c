#include "judgment.h"
#include "biomenoise.h"
#include "cubiomes_profile.h"
#include <stddef.h>

static int built_in(const MbJudge *j, const int64_t climate[6], MbJudgeCursor *cursor)
{
    return mb_index_biome(j->index, climate, cursor ? &cursor->packed : NULL);
}

static int external(const MbJudge *j, const int64_t climate[6], MbJudgeCursor *cursor)
{
    /* Explicit preorder profile exports follow the same cold semantics
     * as the built-in release tree. Keep the old coarse stride preview. */
    return cv_table_biome(j->table, climate,
        cursor && j->table->order != CV_BIOME_TABLE_SUBTREE_END ? &cursor->packed : NULL);
}

static int vendor(const MbJudge *j, const int64_t climate[6], MbJudgeCursor *cursor)
{
    return climateToBiome(j->backend, (const uint64_t *)climate,
        cursor ? &cursor->vendor : NULL);
}

MbJudge mb_judge(int backend, const MbBiomeIndex *index, const CvBiomeTable *table,
    const int *rules, int rule_count)
{
    return (MbJudge){table ? external : index ? built_in : vendor,
        backend, table ? NULL : index, table, rules, rule_count};
}

int mb_rule_override(const int64_t climate[6], const int *bounds, int count, int fallback)
{
    for (int rule = 0; rule < count; ++rule, bounds += NP_MAX*2) {
        int i = 0;
        while (i < NP_MAX && climate[i] >= bounds[2*i] && climate[i] <= bounds[2*i+1]) ++i;
        if (i == NP_MAX) return 256 + rule;
    }
    return fallback;
}
