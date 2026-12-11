# Legacy Java oracle (1.7–1.12)

This harness compares block-scale, normal Overworld biome IDs, not terrain blocks,
structures, oceans at other scales, or customized/large-biome presets. Old vanilla
biomes here are two-dimensional: the native API uses Y=64; the game takes only X/Z.

1. Build the C library with CMake. Install a JDK 8 (both java and javac).
2. From the repository root, run:

       python3 tools/vanilla_legacy_early.py --jdk /path/to/jdk8 \
           --library build/libCubiomesProfile.so --cache /tmp/early-vanilla \
           --out compat-evidence/legacy_early --jobs 2

   Add `--versions 1.7.2 1.9.3 1.12.2` to run a subset. The JAR cache uses about
   350 MiB. Each oracle JVM has a 256 MiB heap limit; choose concurrency
   accordingly. The launcher manifest is fetched fresh; referenced version
   metadata and unmodified fat server JAR are SHA-1 checked against Mojang.

3. Each JAR runs independently; no vanilla server is started. The script locates
   the obfuscated layer factory by JVM signatures, invokes registry bootstrap
   where the game requires one, and explicitly selects the world type whose
   **actual runtime name** is “default”. It calls the final Voronoi layer, not
   the quarter-scale climate/river parent. Only the server's output integers
   are compared with the native C library; no game implementation is copied.
   `sample-set.json` documents the exact seeds, tile origins and ordering.
4. Each release JSON includes the server hash, observed symbols, vanilla and
   native output checksums, total comparisons, mismatch count and up to 12
   reproducing positions. A failed oracle is reported as **untested**, never as
   zero mismatches. A zero mismatch count is a sample, not proof of full parity.

The official launcher lists 33 **release** IDs in this interval, beginning with
1.7.2. In this scope “1.7” is a family, not an additional vanilla server JAR.
