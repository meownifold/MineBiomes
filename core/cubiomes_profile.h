#pragma once
#include <stdint.h>

#if defined(CV_STATIC)
#define CV_API
#elif defined(_WIN32) && defined(CV_BUILD_DLL)
#define CV_API __declspec(dllexport)
#elif defined(_WIN32)
#define CV_API __declspec(dllimport)
#else
#define CV_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

enum CvStatus {
    CV_OK = 0,
    CV_INVALID = -1,
    CV_UNSUPPORTED = -2,
    CV_GENERATION_FAILED = -3,
    CV_REGION_LIMIT = -4
};

typedef struct { int x, z; } CvPos;
enum CvClimateSampling {
    CV_CLIMATE_AUTO = 0,
    CV_CLIMATE_1_18 = 1,
    CV_CLIMATE_26_3 = 2
};

#define CV_BIOME_TABLE_SUBTREE_END (-1)

enum CvCapabilities {
    CV_CAP_OVERWORLD = 1, CV_CAP_NETHER = 2, CV_CAP_END = 4,
    CV_CAP_CLIMATE = 8, CV_CAP_STRUCTURES = 16, CV_CAP_LARGE_BIOMES = 32
};
enum { MB_ICE_CAVES = 189 };
CV_API int cv_version_capabilities(int mc);

/* Version IDs are local to the compiled cubiomes revision. Persist names only.
 * All returned strings are static UTF-8 and remain owned by the DLL. */
CV_API int cv_version_count(void);
CV_API const char *cv_version_name(int mc);
CV_API int cv_version_id(const char *name);

/* Exact official releases, distinct from the bundled engine aliases above.
 * Indexes are zero-based; mb_release_id returns 0 if unknown or unavailable.
 * A nonzero release handle is accepted by all cv_* query functions.
 * Availability is not a parity or terrain/structures claim. */
enum MbReleaseEra {
    MB_RELEASE_UNKNOWN = 0, MB_RELEASE_LEGACY = 1, MB_RELEASE_MODERN = 2,
    MB_RELEASE_ANCIENT = 3 /* reserved */
};
CV_API int mb_release_count(void);
CV_API const char *mb_release_name(int index);
CV_API const char *mb_release_recipe(int index);
CV_API const char *mb_release_server_sha1(int index);
CV_API int mb_release_era(int index);
CV_API int mb_release_id(const char *version);

/* In-process accelerator interface. Use handles from this build, never
 * serialize them. Unknown kernels return CV_UNSUPPORTED so the caller can
 * use cv_biomes instead of silently substituting an older release. */
enum MbSampler { MB_UNCLAMPED_118, MB_ROUNDED_1182, MB_FP64, MB_FP32_263 };
enum MbClassifier { MB_VENDOR_TABLE, MB_TREE_263, MB_TREE_264 };
typedef struct { int generator, sampler, classifier; } MbOverworldRecipe;
CV_API int mb_overworld_recipe(int version, MbOverworldRecipe *out);
CV_API int mb_validate_map(int mc, int dim, int large, int scale, int cell_x, int cell_z,
    int block_y, int width, int height);

CV_API int cv_supports_climate(int mc, int dim);
CV_API const char *cv_biome_name(int mc, int biome);
CV_API int cv_biome_color(int biome);
CV_API int cv_biome_available(int mc, int dim, int biome);

/* Origins use cells of scale 1/4/16/64/256. Y is always a block coordinate.
 * Layer 0 is the biome map. Layers 1..6 are the full-octave Qt viewer
 * temperature, humidity, continentalness, erosion, depth and weirdness maps.
 * Pixels/IDs are row-major, with north at the top. */
CV_API int cv_render(int mc, uint64_t seed, int dim, int large, int layer, int scale,
    int cell_x, int cell_z, int block_y, int width, int height, uint8_t *bgra, int byte_count);
CV_API int cv_climate_values(int mc, uint64_t seed, int large, int layer, int scale,
    int cell_x, int cell_z, int block_y, int width, int height, int *values, int capacity);
CV_API int cv_biomes(int mc, uint64_t seed, int dim, int large, int scale,
    int cell_x, int cell_z, int block_y, int width, int height, int *ids, int capacity);
/* Each ordered rule holds six inclusive min/max pairs in climate parameter
 * order, in units of 1/10000. A match emits 256 + the first matching index. */
CV_API int cv_biomes_with_rules(int mc, uint64_t seed, int large, int scale,
    int cell_x, int cell_z, int block_y, int width, int height,
    const int *bounds, int rule_count, int *ids, int capacity);
/* Modern Overworld only. Each Double Perlin override has a unique channel
 * (0 temperature, 1 humidity, 2 continentalness, 3 erosion, 4 offset,
 * 5 weirdness), a first octave, a length, 16 amplitude slots and two salts.
 * Salts are the two big-endian words of the noise resource name's MD5.
 * Layer 0 yields biome IDs; layers 1..6 yield climate in units of 1/10000.
 * Optional biome tables use cubiomes stride layout, or CV_BIOME_TABLE_SUBTREE_END.
 * param_count counts pairs (params has 2*param_count entries). Set order
 * and all table counts to zero to retain the selected generator's table. */
CV_API int cv_configured_values(int mc, uint64_t seed, int large, int layer, int scale,
    int cell_x, int cell_z, int block_y, int width, int height,
    const int *channels, const int *first_octaves, const int *lengths,
    const double *amplitudes, const uint64_t *salts, int noise_count,
    const int *bounds, int rule_count, int *values, int capacity,
    int order, const int *steps, int step_count, const int *params, int param_count,
    const uint64_t *nodes, int node_count);
/* sampling=CV_CLIMATE_AUTO selects the generator's vanilla sampler.
 * biome_mc=0 selects the generator's classifier. A named built-in and an
 * external table are mutually exclusive. All other arguments match
 * cv_configured_values. */
CV_API int cv_configured_values_ex(int mc, int sampling, int biome_mc, uint64_t seed,
    int large, int layer, int scale, int cell_x, int cell_z, int block_y, int width, int height,
    const int *channels, const int *first_octaves, const int *lengths,
    const double *amplitudes, const uint64_t *salts, int noise_count,
    const int *bounds, int rule_count, int *values, int capacity,
    int order, const int *steps, int step_count, const int *params, int param_count,
    const uint64_t *nodes, int node_count);
/* Exact cold Modern Overworld climate. For scale 1, x/y/z are block
 * coordinates. For scale 4 all three coordinates are quart coordinates.
 * Writes six 1/10000 climate integers on success. */
CV_API int mb_climate6(int version, uint64_t seed, int large, int scale,
    int x, int y, int z, int64_t climate[6]);

/* Cold, exact Modern Overworld biome for each input seed at one block.
 * The input and output arrays must not overlap; results retain input order. */
CV_API int mb_seed_biomes(int version, int large, int x, int y, int z,
    const uint64_t *seeds, int count, int *biomes, int capacity);

CV_API int cv_climate_extreme(int mc, int layer, int maximum);
CV_API int cv_biome_at(int mc, uint64_t seed, int dim, int large, int x, int y, int z);
/* The sampled climate value uses cubiomes' units of 1/10000. */
CV_API int cv_climate_at(int mc, uint64_t seed, int large, int layer,
    int x, int y, int z, int *value);

CV_API int cv_structure_type_count(void);
CV_API const char *cv_structure_name(int mc, int dim, int type);
/* Rectangle endpoints are inclusive block coordinates. Returns number written,
 * capacity+1 on truncation, or a negative CvStatus. */
CV_API int cv_structures(int mc, uint64_t seed, int dim, int large, int type,
    int min_x, int min_z, int max_x, int max_z, CvPos *points, int capacity);

#ifdef __cplusplus
}
#endif
