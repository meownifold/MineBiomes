#include "modern.h"
#include "cubiomes_profile.h"
#include <stdlib.h>

static int evaluate(const MbModernPlan *p, const Generator *g, int x, int y, int z,
    int shift, int layer, MbJudgeCursor *cursor)
{
    int64_t climate[6];
    p->sample(&g->bn, x, y, z, shift, layer, climate);
    if (layer) return (int)climate[layer-1];
    int biome = p->judge.evaluate(&p->judge, climate, cursor);
    return p->judge.rule_count ? mb_rule_override(climate, p->judge.rules, p->judge.rule_count, biome) : biome;
}

int mb_modern_at(const MbModernPlan *p, const Generator *g, int x, int y, int z)
{
    int sx, sy, sz;
    voronoiAccess3D(g->sha, x, y, z, &sx, &sy, &sz);
    return evaluate(p, g, sx, sy, sz, 1, 0, NULL);
}

int mb_modern_map(const MbModernPlan *p, const Generator *g, Range r, int layer, int *ids)
{
    if (r.scale == 1 && r.sx == 1 && r.sz == 1) {
        int sx, sy, sz;
        voronoiAccess3D(g->sha, r.x, r.y, r.z, &sx, &sy, &sz);
        *ids = evaluate(p, g, sx, sy, sz, 1, layer, NULL);
        return CV_OK;
    }
    Range src = r.scale == 1 ? getVoronoiSrcRange(r) : r;
    int *samples = ids;
    if (r.scale == 1) {
        samples = malloc((size_t)src.sx * src.sy * src.sz * sizeof(*samples));
        if (!samples) return CV_GENERATION_FAILED;
    }
    /* Dense viewer maps amortize each quart sample over multiple blocks;
     * coarse, unshifted previews are not exact seed queries. */
    int step = r.scale > 4 ? r.scale / 4 : 1;
    MbJudgeCursor preview = {.packed = -1, .vendor = 0};
    MbJudgeCursor *cursor = !p->judge.index && r.scale > 4 ? &preview : NULL;
    for (int y = 0; y < src.sy; ++y)
        for (int z = 0; z < src.sz; ++z)
            for (int x = 0; x < src.sx; ++x)
                samples[(y*src.sz + z)*src.sx + x] = evaluate(p, g,
                    (src.x+x)*step + step/2, src.y+y, (src.z+z)*step + step/2,
                    r.scale <= 4, layer, cursor);
    if (r.scale == 1) {
        for (int z = 0; z < r.sz; ++z)
            for (int x = 0; x < r.sx; ++x) {
                int sx, sy, sz;
                voronoiAccess3D(g->sha, r.x+x, r.y, r.z+z, &sx, &sy, &sz);
                ids[z*r.sx+x] = samples[((sy-src.y)*src.sz + sz-src.z)*src.sx + sx-src.x];
            }
        free(samples);
    }
    return CV_OK;
}
