# Java 26.1–26.4: normal Overworld biome fixtures

Each release's JSON records its official launcher descriptor and server URL, both SHA-1s, server byte size, an independent JAR run, the native release key, and separate single-point and batch comparison counts. Compressed TSV fixtures are addressed by the SHA-256 of their **uncompressed** bytes. Columns: signed seed, block X, Y, Z, and vanilla biome key. Identical results share a fixture file, not a shared JAR run. No Mojang JARs are distributed.

| Release | Seeds | Distinct block samples | Native mismatches | Batch mismatches (1,024 of those blocks) |
|:--------|------:|-----------------------:|------------------:|----------------------------------------:|
| 26.1    | 10 | 3,587 | 0 | 0 |
| 26.1.1  | 10 | 3,587 | 0 | 0 |
| 26.1.2  | 10 | 3,587 | 0 | 0 |
| 26.2    | 10 | 3,587 | 0 | 0 |
| 26.3    | 10 | 3,587 | 0 | 0 |
| 26.4    | 10 | 3,587 | 0 | 0 |

## Scope and differences

The oracle loads the server's vanilla built-in datapack and normal preset, constructs its RandomState and samples BiomeManager.getBiome at block scale. Each lookup clears the multi-noise R-tree's per-thread last-result cursor, corresponding to a fresh deterministic lookup rather than order-dependent traversal on ties. No server is started, port opened or save generated. The corpus is 2,560 deterministic random positions (positive and negative X/Z to ±29,000,000, Y from −64 to 319, signed-long edge-case seeds), a targeted 32×32 ice-cave probe, and three regression positions. Results establish parity on those inputs, not exhaustive world parity, structure generation, custom datapacks, large biomes or other dimensions.

The three 26.1.x JARs produced byte-identical fixtures on the corpus. Relative to the preceding release tested, 26.2 changed 13 rows, 26.3 changed 12 and 26.4 changed 353. Of these, 343 were mushroom fields becoming ice caves in 26.4. The sample deliberately targets a cave; these counts are not estimates of the fraction of the world that changes.

## Reproduce

Use a Java 25 JDK, Python 3.9+, and a native build with the local 26.4 index generated as described in the main README. Keep the download cache outside the source tree. From the project root (Linux example):

```sh
python3 tools/vanilla_modern_26.py --java /path/to/jdk-25/bin/java \
  --lib build-compat/libCubiomesProfile.so --cache /tmp/minebiomes-official-26 \
  --out /tmp/minebiomes-26-recheck
```

Add `--release 26.1.2` to check one version. The launcher manifest is fetched from Mojang by default; an explicit `--manifest` path can point to a previously downloaded official manifest. Every version descriptor and server JAR is verified by its official SHA-1 before loading. Native calls resolve the exact release with `mb_release_id`; an unknown ID is a failure, not a fallback to the latest version.
