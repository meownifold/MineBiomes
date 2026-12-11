#include "spec.h"
#include "releases.h"
#include "cubiomes_profile.h"
#include "util.h"
#include <string.h>

#include "26.3/overworld.h"
#include "26.4/overworld.h"

static const MbBiomeIndex index263 = {
    release263_parameters, release263_nodes,
    sizeof(release263_nodes) / sizeof(*release263_nodes), MB_INTERVAL_CLOSED
};
static const MbBiomeIndex index264 = {
    release264_parameters, release264_nodes,
    sizeof(release264_nodes) / sizeof(*release264_nodes), MB_INTERVAL_HALF_OPEN
};
static const MbBiomeInfo ice_caves = {MB_ICE_CAVES, "ice_caves", 0x92cfea};
static const MbVersionSpec release263 = {
    .name = "26.3", .backend = MC_26_3, .sample = mb_sample_26_3, .overworld = &index263,
    .supports_structures = 1, .supports_large_biomes = 1
};
static const MbVersionSpec release264 = {
    .name = "26.4", .backend = MC_26_3, .sample = mb_sample_26_3, .overworld = &index264,
    .overworld_only = 1, .supports_large_biomes = 1, .extra_biomes = &ice_caves, .extra_count = 1
};

enum { MB_ENGINE_26_4 = MC_NEWEST + 1 };

int mb_version_count(void)
{
    return MB_ENGINE_26_4;
}

const char *mb_version_name(int id)
{
    const MbReleaseEntry *release = mb_find_release_id(id);
    if (release) return release->name;
    if (id < MC_B1_7 || id > mb_version_count()) return NULL;
    return id == MB_ENGINE_26_4 ? release264.name : mc2str(id);
}

int mb_version_id(const char *name)
{
    if (!name) return MC_UNDEF;
    return strcmp(name, release264.name) == 0 ? MB_ENGINE_26_4 : str2mc(name);
}

int mb_version_resolve(int id, MbVersionSpec *out)
{
    const MbReleaseEntry *release = mb_find_release_id(id);
    if (release) {
        if (!mb_version_resolve(mb_version_id(release->recipe), out)) return 0;
        out->name = release->name;
        out->overworld_only = 1;
        out->supports_structures = 0;
        out->supports_large_biomes = 0;
        out->legacy_column_zoom = release->overworld_mode == MB_OW_CONSTANT_COLUMN;
        if (release->overworld_mode == MB_OW_CLIMATE_UNCLAMPED) out->sample = mb_sample_unclamped;
        else if (release->overworld_mode == MB_OW_CLIMATE_CLAMPED && out->sample == mb_sample_unclamped)
            out->sample = mb_sample_1182;
        return 1;
    }
    if (id < MC_B1_7 || id > mb_version_count()) return 0;
    if (id == MB_ENGINE_26_4) *out = release264;
    else if (id == MC_26_3) *out = release263;
    else *out = (MbVersionSpec){
        .name = mc2str(id), .backend = id, .supports_structures = 1,
        .supports_large_biomes = 1,
        .sample = id < MC_1_18 ? NULL : id == MC_1_18 ? mb_sample_unclamped : mb_sample_fp64
    };
    return 1;
}

int mb_overworld_recipe(int version, MbOverworldRecipe *out)
{
    MbVersionSpec spec;
    if (!out || !mb_version_resolve(version, &spec)) return CV_INVALID;
    MbOverworldRecipe recipe = { .generator = spec.backend };
    if (spec.sample == mb_sample_unclamped) recipe.sampler = MB_UNCLAMPED_118;
    else if (spec.sample == mb_sample_1182) recipe.sampler = MB_ROUNDED_1182;
    else if (spec.sample == mb_sample_fp64) recipe.sampler = MB_FP64;
    else if (spec.sample == mb_sample_26_3) recipe.sampler = MB_FP32_263;
    else return CV_UNSUPPORTED;

    if (!spec.overworld) recipe.classifier = MB_VENDOR_TABLE;
    else if (spec.overworld == &index263) recipe.classifier = MB_TREE_263;
    else if (spec.overworld == &index264) recipe.classifier = MB_TREE_264;
    else return CV_UNSUPPORTED;
    *out = recipe;
    return CV_OK;
}

const MbBiomeInfo *mb_version_extra_biome(const MbVersionSpec *spec, int id)
{
    for (unsigned i = 0; i < spec->extra_count; ++i)
        if (spec->extra_biomes[i].id == id) return &spec->extra_biomes[i];
    return NULL;
}

int mb_extra_biome_color(int id)
{
    return id == ice_caves.id ? ice_caves.color : -1;
}
