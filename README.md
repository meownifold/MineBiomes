# MineBiomes

A native seed-search engine and biome library for Minecraft Java Edition.
Version recipes share noise, climate and classification kernels. The repository
includes the pinned generator sources and the [history of cubiomes-p](https://github.com/meownifold/MineBiomes/commit/3df0e9f246bff626a0e0802383d88424f294d541).

| Layer | Responsibility |
| --- | --- |
| [Generation](core/generation.c) | Seed/initialize noise and evaluate raw Perlin stacks. The 26.3 kernel keeps coordinates and lattice selection in FP64, with FP32 interpolation and octave accumulation. |
| [Sampling](core/sampling.c) | Shift coordinates, assemble the six climate values including spline/depth, then quantize to integer 1/10000 units. |
| [Judgment](core/judgment.c) | Map a climate vector to a biome. The ordered 26.3/26.4 trees share [a compact evaluator](core/biome_index.c) but use different interval rules. |

[Version recipes](version/README.md) compose these layers in code. 26.3 and 26.4
share the first two. A single block selects its exact Voronoi source before
evaluating climate; dense maps reuse each sampled quart. Search dispatches
one recipe per native batch; the vendor generator is still used for seed
initialization, older raw-noise kernels, Legacy and the non-Overworld
compatibility paths. Legacy is categorical, not fake six-dimensional climate.

## Build and run

Requires CMake 3.18+, Python 3.9+ (3.10+ for the full release replay), and a GNU-compatible C compiler. Use
MinGW-w64 GCC for Windows x64. A plain clone or source ZIP is sufficient.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCUBIOMES_PROFILE_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
./build/minebiomes versions
./build/minebiomes probe 26.4 8675309 1472 0 352
./build/minebiomes search 26.4 8675309 1 1472 0 352 minecraft:ice_caves
```

The CLI uses exact release IDs and normal Overworld block coordinates.
Search (Modern only) scans a consecutive unsigned 64-bit range, accepting
and printing Minecraft's signed seed notation. Matches are written to
stdout and the count to stderr. No JAR, server, network connection, or
runtime JSON is needed to build or run the built-in 26.4 support.

### Library and viewer compatibility

For a source-level replacement for original Cubitect Cubiomes, see the
[drop-in compatibility guide](CUBIOMES-COMPAT.md). The internal generator in
[`vendor/cubiomes`](vendor/cubiomes) is available to CMake consumers through
`MineBiomes::Generator`. Use `MineBiomes::MineBiomes` for release-aware queries.

The `CubiomesProfile` library name, `cv_*` C ABI, and `Cubiomes.Profile`
.NET 8 API are retained. Stock C entry points include `mb_release_id`,
`mb_climate6` (six-channel block or quart probe) and `mb_seed_biomes` (native
batch). .NET exposes `ReleaseCatalog.Releases()`,
`ProfileRegion.FromRelease(...)`, `ProfileGenerator.Climate6`, and
`ProfileGenerator.SeedBiomes`. Existing [JSON profiles](PROFILES.md) still work
for opt-in custom data; they are not required to add a built-in version.

On Linux:

```sh
export LD_LIBRARY_PATH="$PWD/build"
dotnet run --project tests/ProfileChecks.csproj -c Release -- --native-26.4
dotnet run --project sample/ProfileQuery.csproj -- examples/modern-release-profile.json -3829811542736183482 68148 77 80990
```

On Windows add the DLL directory to `PATH`. The CMake build also supports
`-DCUBIOMES_DIR=/path/to/pinned/cubiomes` and `cmake --install`.

## Scope and verification

The exact catalog has **85 stable releases**: 52 Legacy (1.7.2–1.17.1) and
33 Modern (1.18–26.4). The Mojang launcher has no separate stable ID `1.7`;
the old family alias is kept. Ancient (before 1.7) is reserved, not
implemented as exact releases. Exact handles cover the normal Overworld
biome query. The built-in 26.3/26.4 aliases also provide sampled Large Biomes
support; 26.4 rejects Nether, End and structures. Terrain is out of scope.
Scales above 4 are unshifted viewer previews, not exact seed filters.
Point/seed classification is cold, so query order does not affect it;
vanilla's warm world-generation lookup can remember a previous leaf on a tie.

See [VERIFICATION.md](VERIFICATION.md) for the compatibility replay,
layer-specific JAR checks, limits, and benchmark. See [NOTICE.md](NOTICE.md)
for provenance. Mojang JARs are test oracles only and are not distributed.
