#include "cubiomes_profile.h"
#include "biome_table.h"
#include "spec.h"
#include "legacy.h"
#include "modern.h"

#include "finders.h"
#include "util.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

static int world_status(int mc, int dim, int large)
{
    if (dim < DIM_NETHER || dim > DIM_END || (large != 0 && large != 1))
        return CV_INVALID;
    MbVersionSpec spec;
    if (!mb_version_resolve(mc, &spec)) return CV_INVALID;
    if ((spec.overworld_only && dim != DIM_OVERWORLD) || (large && !spec.supports_large_biomes))
        return CV_UNSUPPORTED;
    if (dim == DIM_END && spec.backend < MC_1_0)
        return CV_UNSUPPORTED;
    return CV_OK;
}

static int valid_coordinate(int64_t block)
{
    return block >= -30000000 && block <= 30000000;
}

int mb_validate_map(int mc, int dim, int large, int scale, int x, int z, int y,
    int width, int height)
{
    int status = world_status(mc, dim, large);
    if (status != CV_OK)
        return status;
    if (scale != 1 && scale != 4 && scale != 16 && scale != 64 && scale != 256)
        return CV_INVALID;
    if (width < 1 || width > 2048 || height < 1 || height > 2048 || y < -2048 || y > 2047)
        return CV_INVALID;
    if (!valid_coordinate((int64_t)x * scale) || !valid_coordinate((int64_t)z * scale) ||
        !valid_coordinate(((int64_t)x + width - 1) * scale) ||
        !valid_coordinate(((int64_t)z + height - 1) * scale))
        return CV_INVALID;
    return CV_OK;
}

int cv_version_count(void)
{
    return mb_version_count();
}

const char *cv_version_name(int mc)
{
    return mb_version_name(mc);
}

int cv_version_id(const char *name)
{
    return mb_version_id(name);
}

int cv_supports_climate(int mc, int dim)
{
    return (cv_version_capabilities(mc) & CV_CAP_CLIMATE) && dim == DIM_OVERWORLD;
}

int cv_version_capabilities(int mc)
{
    MbVersionSpec spec;
    if (!mb_version_resolve(mc, &spec)) return 0;
    int flags = CV_CAP_OVERWORLD;
    if (!spec.overworld_only) {
        flags |= CV_CAP_NETHER;
        if (spec.backend >= MC_1_0) flags |= CV_CAP_END;
    }
    if (spec.backend >= MC_1_18) flags |= CV_CAP_CLIMATE;
    if (spec.supports_structures) flags |= CV_CAP_STRUCTURES;
    if (spec.supports_large_biomes) flags |= CV_CAP_LARGE_BIOMES;
    return flags;
}

const char *cv_biome_name(int mc, int biome)
{
    MbVersionSpec spec;
    if (!mb_version_resolve(mc, &spec) || biome < 0 || biome > 255)
        return NULL;
    const MbBiomeInfo *info = mb_version_extra_biome(&spec, biome);
    if (info) return info->name;
    return biome2str(spec.backend, biome);
}

int cv_biome_color(int biome)
{
    unsigned char colors[256][3];
    if (biome < 0 || biome > 255)
        return CV_INVALID;
    int extra = mb_extra_biome_color(biome);
    if (extra >= 0) return extra;
    initBiomeColors(colors);
    return colors[biome][0] << 16 | colors[biome][1] << 8 | colors[biome][2];
}

int cv_biome_available(int mc, int dim, int biome)
{
    if (world_status(mc, dim, 0) != CV_OK || biome < 0 || biome > 255)
        return 0;
    MbVersionSpec spec;
    if (!mb_version_resolve(mc, &spec)) return 0;
    if (dim == DIM_OVERWORLD)
        return spec.overworld ? mb_index_has(spec.overworld, biome) : isOverworld(spec.backend, biome);
    if (dim == DIM_NETHER && mc < MC_1_16_1)
        return biome == nether_wastes;
    return biomeExists(mc, biome) && getDimension(biome) == dim;
}

int cv_climate_extreme(int mc, int layer, int maximum)
{
    if (!cv_supports_climate(mc, DIM_OVERWORLD) || layer < 1 || layer > NP_MAX ||
        (maximum != 0 && maximum != 1))
        return 0;
    MbVersionSpec spec;
    if (!mb_version_resolve(mc, &spec)) return 0;
    return getBiomeParaExtremes(spec.backend)[(layer - 1)*2 + maximum];
}

static MbModernPlan stock_plan(const MbVersionSpec *spec)
{
    return (MbModernPlan){spec->sample, mb_judge(spec->backend, spec->overworld, NULL, NULL, 0)};
}

static int generate_map(int mc, uint64_t seed, int dim, int large, int layer,
    int scale, int x, int z, int y, int width, int height, int **result)
{
    int status = mb_validate_map(mc, dim, large, scale, x, z, y, width, height);
    if (status != CV_OK) return status;
    if (layer < 0 || layer > NP_MAX) return CV_INVALID;
    MbVersionSpec spec;
    if (!mb_version_resolve(mc, &spec)) return CV_INVALID;
    int modern = spec.sample && dim == DIM_OVERWORLD;
    if (layer && !modern) return CV_UNSUPPORTED;
    Range r = {scale, x, z, width, height, scale == 1 ? y : floordiv(y, 4), 1};
    Generator g;
    if (modern) {
        int *ids = malloc((size_t)width * height * sizeof(*ids));
        if (!ids) return CV_GENERATION_FAILED;
        mb_prepare_seed(&g, spec.backend, seed, large);
        MbModernPlan plan = stock_plan(&spec);
        status = mb_modern_map(&plan, &g, r, layer, ids);
        if (status == CV_OK) *result = ids;
        else free(ids);
        return status;
    }
    setupGenerator(&g, spec.backend, large | FORCE_OCEAN_VARIANTS);
    applySeed(&g, dim, seed);
    if (spec.legacy_column_zoom && scale == 1)
        return mb_legacy_column_map(&g, r, result);
    return mb_vendor_map(&g, r, result);
}

int cv_render(int mc, uint64_t seed, int dim, int large, int layer, int scale,
    int cell_x, int cell_z, int block_y, int width, int height, uint8_t *bgra, int byte_count)
{
    if (!bgra || width < 1 || width > 2048 || height < 1 || height > 2048 ||
        byte_count < width * height * 4)
        return CV_INVALID;
    int *values;
    int status = generate_map(mc, seed, dim, large, layer, scale, cell_x, cell_z,
        block_y, width, height, &values);
    if (status != CV_OK)
        return status;

    if (layer == 0) {
        unsigned char colors[256][3];
        initBiomeColors(colors);
        MbVersionSpec spec;
        if (!mb_version_resolve(mc, &spec)) { free(values); return CV_INVALID; }
        for (unsigned j = 0; j < spec.extra_count; ++j) {
            const MbBiomeInfo *info = &spec.extra_biomes[j];
            colors[info->id][0] = (uint8_t)(info->color >> 16);
            colors[info->id][1] = (uint8_t)(info->color >> 8);
            colors[info->id][2] = (uint8_t)info->color;
        }
        for (int i = 0; i < width * height; i++) {
            int id = values[i];
            if (id < 0 || id > 255) {
                free(values);
                return CV_GENERATION_FAILED;
            }
            uint8_t *pixel = bgra + 4*i;
            pixel[0] = colors[id][2];
            pixel[1] = colors[id][1];
            pixel[2] = colors[id][0];
            pixel[3] = 255;
        }
    } else {
        int limit_min = cv_climate_extreme(mc, layer, 0);
        int limit_max = cv_climate_extreme(mc, layer, 1);
        for (int i = 0; i < width * height; i++) {
            double level = (values[i] - limit_min) / (double)(limit_max - limit_min);
            uint8_t gray = level <= 0 ? 0 : level >= 1 ? 255 : (uint8_t)(255 * level);
            uint8_t *pixel = bgra + 4*i;
            pixel[0] = pixel[1] = pixel[2] = gray;
            pixel[3] = 255;
        }
    }
    free(values);
    return CV_OK;
}

static int read_values(int mc, uint64_t seed, int dim, int large, int layer, int scale,
    int cell_x, int cell_z, int block_y, int width, int height, int *ids, int capacity)
{
    if (!ids || (int64_t)width * height > capacity)
        return CV_INVALID;
    int *values;
    int status = generate_map(mc, seed, dim, large, layer, scale, cell_x, cell_z,
        block_y, width, height, &values);
    if (status == CV_OK) {
        memcpy(ids, values, (size_t)width * height * sizeof(*ids));
        free(values);
    }
    return status;
}

int cv_biomes(int mc, uint64_t seed, int dim, int large, int scale,
    int cell_x, int cell_z, int block_y, int width, int height, int *ids, int capacity)
{
    return read_values(mc, seed, dim, large, 0, scale, cell_x, cell_z, block_y, width, height, ids, capacity);
}

int cv_climate_values(int mc, uint64_t seed, int large, int layer, int scale,
    int cell_x, int cell_z, int block_y, int width, int height, int *values, int capacity)
{
    if (layer < 1 || layer > NP_MAX) return CV_INVALID;
    return read_values(mc, seed, DIM_OVERWORLD, large, layer, scale, cell_x, cell_z, block_y,
        width, height, values, capacity);
}

int cv_configured_values_ex(int mc, int sampling, int biome_mc, uint64_t seed, int large, int layer, int scale,
    int cell_x, int cell_z, int block_y, int width, int height,
    const int *channels, const int *first_octaves, const int *lengths,
    const double *amplitudes, const uint64_t *salts, int noise_count,
    const int *bounds, int rule_count, int *values, int capacity,
    int order, const int *steps, int step_count, const int *params, int param_count,
    const uint64_t *nodes, int node_count)
{
    int status = mb_validate_map(mc, DIM_OVERWORLD, large, scale, cell_x, cell_z, block_y, width, height);
    if (status != CV_OK)
        return status;
    if (!cv_supports_climate(mc, DIM_OVERWORLD))
        return CV_UNSUPPORTED;
    if (!values || width*height > capacity || rule_count < 0 || rule_count > 256 ||
        (rule_count && !bounds) || layer < 0 || layer > NP_MAX ||
        noise_count < 0 || noise_count > NP_MAX ||
        (noise_count && (!channels || !first_octaves || !lengths || !amplitudes || !salts)))
        return CV_INVALID;
    for (int i = 0; i < rule_count * NP_MAX * 2; i += 2) {
        if (bounds[i] > bounds[i+1])
            return CV_INVALID;
    }
    CvBiomeTable table = {order, steps, step_count, params, param_count, nodes, node_count};
    int has_table = order || step_count || param_count || node_count;
    if (has_table && (biome_mc || !cv_table_valid(&table))) return CV_INVALID;
    if (sampling < CV_CLIMATE_AUTO || sampling > CV_CLIMATE_26_3) return CV_INVALID;

    MbVersionSpec spec, decision;
    if (!mb_version_resolve(mc, &spec)) return CV_INVALID;
    decision = spec;
    if (biome_mc && (!mb_version_resolve(biome_mc, &decision) || !decision.sample))
        return CV_UNSUPPORTED;
    MbClimateKernel *sample = sampling == CV_CLIMATE_26_3 ? mb_sample_26_3
        : sampling == CV_CLIMATE_1_18 ? mb_sample_fp64 : spec.sample;
    MbModernPlan plan = {sample, mb_judge(decision.backend, decision.overworld,
        has_table ? &table : NULL, bounds, rule_count)};
    Generator g;
    mb_prepare_seed(&g, spec.backend, seed, large);
    PerlinNoise *storage = NULL;
    if (noise_count) {
        storage = malloc((size_t)noise_count * 32 * sizeof(*storage));
        if (!storage) return CV_GENERATION_FAILED;
        status = mb_override_noise(&g, channels, first_octaves, lengths, amplitudes, salts, noise_count, storage);
    }
    if (status == CV_OK) {
        Range r = {scale, cell_x, cell_z, width, height, scale == 1 ? block_y : floordiv(block_y, 4), 1};
        status = mb_modern_map(&plan, &g, r, layer, values);
    }
    free(storage);
    return status;
}

int cv_configured_values(int mc, uint64_t seed, int large, int layer, int scale,
    int cell_x, int cell_z, int block_y, int width, int height,
    const int *channels, const int *first_octaves, const int *lengths,
    const double *amplitudes, const uint64_t *salts, int noise_count,
    const int *bounds, int rule_count, int *values, int capacity,
    int order, const int *steps, int step_count, const int *params, int param_count,
    const uint64_t *nodes, int node_count)
{
    return cv_configured_values_ex(mc, CV_CLIMATE_AUTO, 0, seed, large, layer, scale,
        cell_x, cell_z, block_y, width, height, channels, first_octaves, lengths,
        amplitudes, salts, noise_count, bounds, rule_count, values, capacity,
        order, steps, step_count, params, param_count, nodes, node_count);
}

int cv_biomes_with_rules(int mc, uint64_t seed, int large, int scale, int cell_x,
    int cell_z, int block_y, int width, int height, const int *bounds, int rule_count,
    int *ids, int capacity)
{
    return cv_configured_values(mc, seed, large, 0, scale, cell_x, cell_z, block_y, width, height,
        NULL, NULL, NULL, NULL, NULL, 0, bounds, rule_count, ids, capacity,
        0, NULL, 0, NULL, 0, NULL, 0);
}

int cv_biome_at(int mc, uint64_t seed, int dim, int large, int x, int y, int z)
{
    if (mb_validate_map(mc, dim, large, 1, x, z, y, 1, 1) != CV_OK) return -1;
    MbVersionSpec spec;
    if (!mb_version_resolve(mc, &spec)) return -1;
    if (spec.sample && dim == DIM_OVERWORLD) {
        MbModernPlan plan = stock_plan(&spec);
        Generator g;
        mb_prepare_seed(&g, spec.backend, seed, large);
        return mb_modern_at(&plan, &g, x, y, z);
    }
    int id;
    return cv_biomes(mc, seed, dim, large, 1, x, z, y, 1, 1, &id, 1) == CV_OK ? id : -1;
}

int mb_climate6(int version, uint64_t seed, int large, int scale, int x, int y, int z,
    int64_t climate[6])
{
    if (!climate || (scale != 1 && scale != 4)) return CV_INVALID;
    int status = mb_validate_map(version, DIM_OVERWORLD, large, scale, x, z, y, 1, 1);
    if (status != CV_OK) return status;
    if (scale == 4 && (y < -512 || y > 511)) return CV_INVALID;
    MbVersionSpec spec;
    if (!mb_version_resolve(version, &spec) || !spec.sample) return CV_UNSUPPORTED;
    Generator g;
    mb_prepare_seed(&g, spec.backend, seed, large);
    if (scale == 1) {
        int qx, qy, qz;
        voronoiAccess3D(g.sha, x, y, z, &qx, &qy, &qz);
        x = qx; y = qy; z = qz;
    }
    spec.sample(&g.bn, x, y, z, 1, 0, climate);
    return CV_OK;
}

int mb_seed_biomes(int version, int large, int x, int y, int z,
    const uint64_t *seeds, int count, int *biomes, int capacity)
{
    if (count < 0 || capacity < count || (count && (!seeds || !biomes))) return CV_INVALID;
    int status = mb_validate_map(version, DIM_OVERWORLD, large, 1, x, z, y, 1, 1);
    if (status != CV_OK) return status;
    MbVersionSpec spec;
    if (!mb_version_resolve(version, &spec) || !spec.sample) return CV_UNSUPPORTED;
    MbModernPlan plan = stock_plan(&spec);
    Generator g;
    setupGenerator(&g, spec.backend, large);
    for (int i = 0; i < count; ++i) {
        /* Reseed the prepared plan in place. Never copy Generator's
         * self-referential pointers and never cache a leaf across seeds. */
        applySeed(&g, DIM_OVERWORLD, seeds[i]);
        biomes[i] = mb_modern_at(&plan, &g, x, y, z);
    }
    return CV_OK;
}

int cv_climate_at(int mc, uint64_t seed, int large, int layer, int x, int y, int z, int *value)
{
    if (!value || layer < 1 || layer > NP_MAX)
        return CV_INVALID;
    int *sample;
    int status = generate_map(mc, seed, DIM_OVERWORLD, large, layer, 1, x, z, y, 1, 1, &sample);
    if (status == CV_OK) {
        *value = sample[0];
        free(sample);
    }
    return status;
}

int cv_structure_type_count(void)
{
    return FEATURE_NUM;
}

const char *cv_structure_name(int mc, int dim, int type)
{
    if (world_status(mc, dim, 0) != CV_OK || !(cv_version_capabilities(mc) & CV_CAP_STRUCTURES))
        return NULL;
    if (type == Stronghold)
        return mc >= MC_B1_8 && dim == DIM_OVERWORLD ? struct2str(type) : NULL;
    StructureConfig config;
    if (!getStructureConfig(type, mc, &config) || config.dim != dim || config.regionSize <= 0)
        return NULL;
    return struct2str(type);
}

static int inside(Pos p, int x0, int z0, int x1, int z1)
{
    return p.x >= x0 && p.x <= x1 && p.z >= z0 && p.z <= z1;
}

int cv_structures(int mc, uint64_t seed, int dim, int large, int type,
    int min_x, int min_z, int max_x, int max_z, CvPos *points, int capacity)
{
    int status = world_status(mc, dim, large);
    if (status != CV_OK) return status;
    if (capacity < 0 || capacity == INT_MAX ||
        (!points && capacity) || min_x > max_x || min_z > max_z ||
        !valid_coordinate(min_x) || !valid_coordinate(min_z) ||
        !valid_coordinate(max_x) || !valid_coordinate(max_z))
        return CV_INVALID;
    if (!cv_structure_name(mc, dim, type))
        return CV_UNSUPPORTED;

    Generator g;
    setupGenerator(&g, mc, large);
    applySeed(&g, dim, seed);
    int count = 0;
    if (type == Stronghold) {
        StrongholdIter sh;
        initFirstStronghold(&sh, mc, seed);
        int total = mc >= MC_1_9 ? 128 : 3;
        for (int i = 0; i < total; i++) {
            /* Modern rings advance independently of the biome search RNG. */
            int nearby = inside(sh.nextapprox, min_x-128, min_z-128, max_x+128, max_z+128);
            nextStronghold(&sh, mc > MC_1_19_2 && !nearby ? NULL : &g);
            if (nearby && inside(sh.pos, min_x, min_z, max_x, max_z)) {
                if (count == capacity)
                    return capacity + 1;
                points[count++] = (CvPos){sh.pos.x, sh.pos.z};
            }
        }
        return count;
    }

    StructureConfig config;
    getStructureConfig(type, mc, &config);
    int region = config.regionSize * 16;
    int rx0 = floordiv(min_x, region), rx1 = floordiv(max_x, region);
    int rz0 = floordiv(min_z, region), rz1 = floordiv(max_z, region);
    if ((int64_t)(rx1-rx0+1) * (rz1-rz0+1) > 65536)
        return CV_REGION_LIMIT;
    SurfaceNoise end_surface;
    if (type == End_City)
        initSurfaceNoise(&end_surface, DIM_END, seed);
    for (int rz = rz0; rz <= rz1; rz++) {
        for (int rx = rx0; rx <= rx1; rx++) {
            Pos p;
            if (!getStructurePos(type, mc, seed, rx, rz, &p) ||
                !inside(p, min_x, min_z, max_x, max_z) ||
                !isViableStructurePos(type, &g, p.x, p.z, 0))
                continue;
            if (type == End_City && !isViableEndCityTerrain(&g, &end_surface, p.x, p.z))
                continue;
            if (!isViableStructureTerrain(type, &g, p.x, p.z))
                continue;
            if (count == capacity)
                return capacity + 1;
            points[count++] = (CvPos){p.x, p.z};
        }
    }
    return count;
}
