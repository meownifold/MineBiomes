#pragma once
#include "biome_index.h"
#include "biome_table.h"

typedef struct {
    int packed;
    uint64_t vendor;
} MbJudgeCursor;

typedef struct MbJudge MbJudge;
typedef int MbJudgeKernel(const MbJudge *, const int64_t climate[6], MbJudgeCursor *);
struct MbJudge {
    MbJudgeKernel *evaluate;
    int backend;
    const MbBiomeIndex *index;
    const CvBiomeTable *table;
    const int *rules;
    int rule_count;
};

MbJudge mb_judge(int backend, const MbBiomeIndex *index, const CvBiomeTable *table,
    const int *rules, int rule_count);
int mb_rule_override(const int64_t climate[6], const int *bounds, int count, int fallback);
