#pragma once
#include "sampling.h"
#include "biome_index.h"

typedef struct {
    int id;
    const char *name;
    int color;
} MbBiomeInfo;

/* A release selects a backend seed recipe, sampling policy and classifier.
 * NULL sample denotes the categorical Legacy path, not six fake channels. */
typedef struct {
    const char *name;
    int backend;
    MbClimateKernel *sample;
    const MbBiomeIndex *overworld;
    int overworld_only;
    int supports_structures;
    int supports_large_biomes;
    int legacy_column_zoom;
    const MbBiomeInfo *extra_biomes;
    unsigned extra_count;
} MbVersionSpec;

int mb_version_count(void);
int mb_version_id(const char *name);
const char *mb_version_name(int id);
int mb_version_resolve(int id, MbVersionSpec *out);
const MbBiomeInfo *mb_version_extra_biome(const MbVersionSpec *spec, int id);
int mb_extra_biome_color(int id);
