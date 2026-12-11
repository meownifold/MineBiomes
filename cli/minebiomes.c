#include "cubiomes_profile.h"

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(FILE *f)
{
    fputs("Usage:\n"
          "  minebiomes versions\n"
          "  minebiomes probe RELEASE SEED X Y Z\n"
          "  minebiomes search RELEASE FIRST_SEED COUNT X Y Z BIOME\n"
          "Coordinates are blocks in the normal Overworld. Search is Modern-only.\n"
          "Seeds accept signed Minecraft decimals or unsigned 64-bit decimals.\n", f);
}

static int block(const char *s, int *out)
{
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (!*s || *end || errno || v < INT_MIN || v > INT_MAX) return 0;
    *out = (int)v;
    return 1;
}

static int bits(const char *s, int permit_negative, uint64_t *out)
{
    char *end;
    errno = 0;
    if (*s == '-') {
        if (!permit_negative || s[1] < '0' || s[1] > '9') return 0;
        intmax_t v = strtoimax(s, &end, 10);
        if (*end || errno || v < INT64_MIN) return 0;
        *out = (uint64_t)v;
    } else {
        if (*s < '0' || *s > '9') return 0;
        uintmax_t v = strtoumax(s, &end, 10);
        if (*end || errno || v > UINT64_MAX) return 0;
        *out = (uint64_t)v;
    }
    return 1;
}

static int biome_id(int mc, const char *name)
{
    int id;
    if (block(name, &id)) return cv_biome_available(mc, 0, id) ? id : -1;
    if (strncmp(name, "minecraft:", 10) == 0) name += 10;
    for (id = 0; id < 256; ++id) {
        const char *candidate = cv_biome_name(mc, id);
        if (candidate && strcmp(candidate, name) == 0 && cv_biome_available(mc, 0, id))
            return id;
    }
    return -1;
}

static void print_seed(uint64_t v)
{
    if (v <= INT64_MAX) printf("%" PRIu64 "\n", v);
    else printf("-%" PRIu64 "\n", (uint64_t)0-v);
}

static int search(int mc, uint64_t first, uint64_t count, int x, int y, int z, int target)
{
    uint64_t seeds[4096], matches = 0;
    int biomes[4096];
    int status = mb_seed_biomes(mc, 0, x, y, z, NULL, 0, NULL, 0);
    if (status != CV_OK) {
        fprintf(stderr, "Invalid coordinates or no Modern search for this release (%d).\n", status);
        return 1;
    }
    for (uint64_t offset = 0; offset < count;) {
        int n = count-offset < 4096 ? (int)(count-offset) : 4096;
        for (int i = 0; i < n; ++i) seeds[i] = first + offset + (unsigned)i;
        status = mb_seed_biomes(mc, 0, x, y, z, seeds, n, biomes, n);
        if (status != CV_OK) return 1;
        for (int i = 0; i < n; ++i) if (biomes[i] == target) {
            print_seed(seeds[i]);
            ++matches;
        }
        offset += n;
    }
    fprintf(stderr, "%" PRIu64 " matches / %" PRIu64 " seeds\n", matches, count);
    return ferror(stdout) ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--help")) {
        usage(stdout);
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "versions")) {
        for (int i = 0; i < mb_release_count(); ++i) puts(mb_release_name(i));
        return 0;
    }
    int is_search = argc == 9 && !strcmp(argv[1], "search");
    int is_probe = argc == 7 && !strcmp(argv[1], "probe");
    if (!is_search && !is_probe) { usage(stderr); return 2; }
    int mc = mb_release_id(argv[2]);
    if (!mc) { fprintf(stderr, "Unsupported exact release: %s\n", argv[2]); return 2; }
    uint64_t seed, count;
    int x, y, z, i = is_search ? 5 : 4;
    if (!bits(argv[3], 1, &seed) || (is_search && !bits(argv[4], 0, &count))
        || !block(argv[i], &x) || !block(argv[i+1], &y) || !block(argv[i+2], &z)) {
        usage(stderr);
        return 2;
    }
    if (is_search) {
        int target = biome_id(mc, argv[8]);
        if (target < 0) { fprintf(stderr, "Unknown biome: %s\n", argv[8]); return 2; }
        return search(mc, seed, count, x, y, z, target);
    }
    int id = cv_biome_at(mc, seed, 0, 0, x, y, z);
    const char *name = id >= 0 ? cv_biome_name(mc, id) : NULL;
    if (!name) { fputs("Biome query failed.\n", stderr); return 1; }
    printf("%d minecraft:%s\n", id, name);
    if (cv_supports_climate(mc, 0)) {
        int64_t q[6];
        if (mb_climate6(mc, seed, 0, 1, x, y, z, q) != CV_OK) return 1;
        printf("climate %" PRId64 " %" PRId64 " %" PRId64 " %" PRId64 " %" PRId64 " %" PRId64 "\n",
            q[0], q[1], q[2], q[3], q[4], q[5]);
    }
    return 0;
}
