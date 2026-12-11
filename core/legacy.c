#include "legacy.h"
#include "cubiomes_profile.h"
#include <stdlib.h>

int mb_vendor_map(Generator *g, Range r, int **result)
{
    int *cache = allocCache(g, r);
    if (!cache)
        return CV_GENERATION_FAILED;
    if (genBiomes(g, cache, r) != 0) {
        free(cache);
        return CV_GENERATION_FAILED;
    }
    *result = cache;
    return CV_OK;
}

#include "legacy_zoom.h"

int mb_legacy_column_map(Generator *g, Range r, int **result)
{
    r.y = 0;
    Range source = getVoronoiSrcRange(r);
    source.y = 0;
    source.sy = 1;
    int *quarts;
    int status = mb_vendor_map(g, source, &quarts);
    if (status != CV_OK) return status;
    int *ids = malloc((size_t)r.sx * r.sz * sizeof(*ids));
    if (!ids) { free(quarts); return CV_GENERATION_FAILED; }

    mb_legacy_zoom_plane(g->sha, r, source, quarts, ids);
    free(quarts);
    *result = ids;
    return CV_OK;
}
