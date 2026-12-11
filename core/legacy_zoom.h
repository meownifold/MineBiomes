#ifndef MB_LEGACY_ZOOM_H
#define MB_LEGACY_ZOOM_H

/* Private kernel shared by native MineBiomes and the Cubitect-compatible
 * source tree. No Generator storage or public ABI dependencies. */
#include "biomenoise.h"

/* Legacy Overworld's constant-column zoomer queries the 3-D fuzzy zoom at
 * block Y=0. Its two Y corners are quart -1 and 0; both look up the same
 * 2-D biome source. Use the matching Mojang JAR's FP64 distance and order,
 * not the upstream bulk plane (whose coordinate/order details differ). */
typedef struct { double x, y, z; } LegacyFiddle;

static double fiddle_component(uint64_t state)
{
    return (((state >> 24) & 1023) / 1024.0 - 0.5) * 0.9;
}

static LegacyFiddle legacy_fiddle(uint64_t sha, int qx, int qy, int qz)
{
    uint64_t s = mcStepSeed(sha, (uint64_t)qx);
    s = mcStepSeed(s, (uint64_t)qy);
    s = mcStepSeed(s, (uint64_t)qz);
    s = mcStepSeed(s, (uint64_t)qx);
    s = mcStepSeed(s, (uint64_t)qy);
    s = mcStepSeed(s, (uint64_t)qz);
    double x = fiddle_component(s);
    s = mcStepSeed(s, sha);
    double y = fiddle_component(s);
    s = mcStepSeed(s, sha);
    return (LegacyFiddle){x, y, fiddle_component(s)};
}

static inline double square(double x)
{
    return x*x;
}

static void legacy_mixed_tile(int *out, int stride, int x0, int x1, int z0, int z1,
    const int labels[4], const LegacyFiddle f[8])
{
    /* Clip calculations as well as stores; a 1x1 lookup is not a full tile.
     * Mojang evaluates (z*z + y*y) + x*x and uses strict less-than.
     * Cache the first sum by row and the X square by column. No FMA. */
    double xx[4][8], zy[4][8];
    for (int i = 0; i < 8; ++i) {
        const int bx = i >> 2, by = (i >> 1) & 1, bz = i & 1;
        double yy = square((0.5 - by) + f[i].y);
        for (int z = z0; z < z1; ++z)
            zy[z][i] = square((z * 0.25 - bz) + f[i].z) + yy;
        for (int x = x0; x < x1; ++x)
            xx[x][i] = square((x * 0.25 - bx) + f[i].x);
    }
    for (int z = z0; z < z1; ++z) {
        for (int x = x0; x < x1; ++x) {
            double best = zy[z][0] + xx[x][0];
            int corner = 0;
            for (int i = 1; i < 8; ++i) {
                double d = zy[z][i] + xx[x][i];
                if (d < best) {
                    best = d;
                    corner = i;
                }
            }
            int bx = corner >> 2, bz = corner & 1;
            out[x-x0] = labels[bx*2 + bz];
        }
        if (z+1 < z1) out += stride;
    }
}

static void mb_legacy_zoom_plane(uint64_t sha, Range r, Range source,
    const int *quarts, int *ids)
{
    /* Work in shifted block coordinates, exactly once. The source origin
     * already floors them to quart coordinates (including negative X/Z). */
    const int x_begin = r.x-2, x_end = x_begin+r.sx;
    const int z_begin = r.z-2, z_end = z_begin+r.sz;
    for (int qz = source.z; qz*4 < z_end; ++qz) {
        int tz = qz*4;
        int z0 = z_begin > tz ? z_begin-tz : 0;
        int z1 = z_end-tz < 4 ? z_end-tz : 4;
        const int *row = quarts + (size_t)(qz-source.z)*source.sx;
        LegacyFiddle fiddle[8];
        int can_reuse_left = 0;
        for (int qx = source.x; qx*4 < x_end; ++qx) {
            int tx = qx*4;
            int x0 = x_begin > tx ? x_begin-tx : 0;
            int x1 = x_end-tx < 4 ? x_end-tx : 4;
            int *out = ids + (size_t)(tz+z0-z_begin)*r.sx + (tx+x0-x_begin);
            const int *q = row + (qx-source.x);
            const int labels[4] = {q[0], q[source.sx], q[1], q[source.sx+1]};
            if (labels[0] == labels[1] && labels[0] == labels[2] && labels[0] == labels[3]) {
                for (int z = z0; z < z1; ++z) {
                    for (int x = x0; x < x1; ++x)
                        out[x-x0] = labels[0];
                    if (z+1 < z1) out += r.sx;
                }
                can_reuse_left = 0;
                continue;
            }
            /* Four right-side jitters of the previous mixed tile become
             * our left edge. Axis distances are recomputed relative to it. */
            for (int i = 0; i < 4; ++i) {
                int y = (i >> 1)-1, z = qz+(i&1);
                fiddle[i] = can_reuse_left ? fiddle[i+4] : legacy_fiddle(sha, qx, y, z);
                fiddle[i+4] = legacy_fiddle(sha, qx+1, y, z);
            }
            can_reuse_left = 1;
            legacy_mixed_tile(out, r.sx, x0, x1, z0, z1, labels, fiddle);
        }
    }
}

#endif
