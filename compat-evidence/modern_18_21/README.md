# Minecraft Java Edition 1.18–1.21.11: independent Overworld biome fixtures

The 27 numbered JSON reports each refer to a **separate official release**. Every release's server bundle and mappings were verified against SHA-1 from its Mojang launcher metadata; the metadata itself was checked against the launcher's version manifest. The runner uses the unmodified inner game and library JARs after verifying the bundle's internal SHA-256 list. No Minecraft binary or mappings are distributed here.

For each version, an in-process Java helper initializes that release's stock registries and normal Overworld generator. Minecraft's own `BiomeManager` selects the noise-quart position from a block position; its own `MultiNoiseBiomeSource` and climate sampler resolve the biome. The index's previous-result cursor is cleared before each point so the comparison is defined independently of query order. Names come from Minecraft's biome registry/holder keys, not the C library. Each expected result is separately compared against the name returned by MineBiomes for the **exact release handle**, not its major-version alias. No server is started.

**1,056 blocks × 27 releases = 28,512 comparisons**. For each of eight seeds, the test includes four fixed points and 128 reproducible random coordinates, including negative and long-distance coordinates; sample heights range from −64 through 319. The populations cover 49–53 distinct biome names per release. This is evidence for cold, default Overworld **biome selection**, not full map equivalence, chunk population, structures, Nether/End, large biomes, datapacks or snapshots. Biome names alone may agree even when the climate vector differs. Populated chunk biome caches, which may clamp vertical quart coordinates and whose tie-breaking can depend on generation order, are not emulated.

Each `expected_sha256` identifies the *uncompressed* UTF-8 contents of a deduplicated `*.txt.gz` file (`seed x y z biome\n`). Identical fixture hashes mean only that these independently run JARs gave the same answers at these points. `boundary-witnesses.json` records a separate, targeted comparison around lookup-table changes; those points are not counted above.

## Reproduce

From the repository root, build the native library using its normal CMake instructions, then use Python 3.10+ and a Java 21 JDK:

```sh
python3 tools/vanilla_modern_18_21.py --mode replay --native build-compat/libCubiomesProfile.so
python3 tools/vanilla_modern_18_21.py --cache /path/to/external/cache --mode all --native build-compat/libCubiomesProfile.so
python3 tools/vanilla_modern_18_21.py --cache /path/to/external/cache --mode boundaries --native build-compat/libCubiomesProfile.so
```

The first command works offline without Java. The second downloads all official 1.18–1.21.x server bundles and mappings (allow ~3 GiB of cache/disk) and regenerates the per-release reports; add `--only 1.19.2 1.19.3` to narrow the run. The final command tests six discriminating coordinates on nine adjacent releases using these cached bundles. `--jobs 1` reduces concurrent memory use. `--java` and `--javac` override the toolchains; use absolute paths. To regenerate into a different directory, use `--out`.

## Depth regression found and fixed

Two y=−64 points initially disagreed in every 1.19+ release. The block Voronoi step selects quart y=−17 for both. The pinned cubiomes sampler extrapolated the vertical gradient below its lower bound. For seed 1 at (27132190,−64,9698879), original 1.20 gave climate (4776,−1325,552,−2471,**11088**,−2352) and savanna; uncorrected C gave depth **11400** and deep_dark. At seed −3829811542736183482, (25170850,−64,11807027), the JAR gave depth **10191** and stony_shore; C gave **10504** and deep_dark. The fixtures contain both cases.

Tracing these same two points in original 1.18 and 1.18.1 proved that these early releases still extrapolate to 11400 and 10504, even though the *names* happen to match in this biome table. Original 1.18.2, 1.19, 1.20 and 1.21.11 yield clamped 11088 and 10191. The packaged default 1.20 and 1.21.11 density function, `data/minecraft/worldgen/density_function/overworld/depth.json`, sets the vertical gradient endpoints to block −64 and +320. The compatibility modes preserve the 1.18.2 transition instead of clamping all releases. The optional Java system property `minebiomes.traceQuart=true` prints vanilla's sampled quart coordinates and six-component vectors.
