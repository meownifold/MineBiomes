# Verification of the layered build

## Windows regression checks

Run `ctest --test-dir build -C Release --output-on-failure` with tests
enabled and Python 3.10 or newer. On Windows x64 with GCC and Ninja, all
eight tests passed. The reported counts describe sampled locations.

* After a sampling, classification or performance change, run the
  `official_edges` test. It checks the saved [server observations](compat-evidence/edges)
  across 69,000 quart locations, including 2,594 adjacent biome changes,
  19,400 probes at Y = −64 blocks and 29,700 near the world border. The
  additional 1.20.6 fixture covers 1,044 exact block decisions.
* At release milestones run all tests, including `official_replay`. It
  verifies coverage of 85 release IDs and 1,039,958 archived comparisons.
  Release IDs and the broader engine aliases have different capabilities.
* For GPU work use the companion MineBiomes-CUDA suite as well. The CUDA
  backend handles 33 modern releases. The other 52 stay on the CPU.
  The viewer's WinUI and Qt adapters have independent map and search tests.

For a single process with a release handle, use `mb_overworld_recipe` to
select the sampler and classifier, then `mb_validate_map` to check a map
request. Maps take a block Y even at scale 4. All three coordinates passed
to `mb_climate6` use the requested scale.

## Original Linux baseline

Base: public cubiomes-p commit `3df0e9f246bff626a0e0802383d88424f294d541`,
with pinned Cubiomes `ff1918ebe6e843d01b1be4371876123ee02827b5`.
Linux x86-64, GCC 14.2, .NET SDK 8.0.428.

## Parity

| Check | Samples | Different climates | Different biomes |
| --- | ---: | ---: | ---: |
| Replay against saved official footprints of all 85 stable releases, normal Overworld | 1,039,958 | Not measured by this corpus | 0 |
| Official 26.2, 26.3, 26.4 normal Overworld, each | 81,920 quart | 0 | 0 |
| Official 26.3 and 26.4 Large Biomes, each | 10,240 quart | 0 | 0 |
| Fresh official 26.4 Large Biomes | 3,587 block | Not measured by this corpus | 0 |
| Fresh official 1.18.2, normal Overworld, five seeds | 20,481 block | 0 | 0 |

The saved 85-release footprints derive from independent official servers
and retain their recorded checksums. The final binary replays those
fixtures, not 85 fresh server startups. Separately, the 26.4 numeric tree
was regenerated from the SHA-1-checked final JAR and matched the shipped
tree byte for byte. The 26.4 Large Biomes block run rechecked a 32×32 tile
via the dense map API. Sample agreement is not an exhaustive proof.

The old shared 1.18.2 sampling arithmetic had 132 depth-only discrepancies
on the new 20,481-point corpus, including seed 0 at block
`(-58318,-28,27272)` (depth 4927 instead of 4928). FP32 folding and
rounding the offset before promotion to the FP64 Y gradient remove those
differences. The exact 1.18.2 recipe alone uses this arithmetic; other
releases keep their own policies. The user's 379 count came from a
different 66,956-point corpus and is not re-counted here.

Unit tests check three raw 26.3 Perlin stack outputs against the JAR,
the seed-293 climate vector (depth 3499), closed versus half-open scores,
singleton intervals, and cold versus warm leaf precedence. Native
version, single-point, tile, batch, CLI and .NET profile checks passed.
The older 26.3 Snapshot 1 table remains only an explicit profile choice,
never the 26.3 built-in release decision tree.

## Run offline or regenerate

```sh
LIB="$PWD/build/libCubiomesProfile.so"
python tests/replay_compat.py "$LIB"
python tests/replay_compat.py "$LIB" --block-climate 1.18.2 compat-evidence/layered/1.18.2-block-climate.tsv.gz
python tests/replay_compat.py "$LIB" --quart 26.3 compat-evidence/layered/26.3-normal-quart-smoke.tsv.gz
python tests/replay_compat.py "$LIB" --quart 26.4 compat-evidence/layered/26.4-large-quart-smoke.tsv.gz --large
```

The small `*-quart-smoke.tsv.gz` files are a representative slice.
Recreate the full quart sets yourself with Java 25:

```sh
python tools/vanilla_index.py quart --version 26.2 --output build/262-quart.tsv
python tools/vanilla_index.py quart --version 26.3 --output build/263-quart.tsv
python tools/vanilla_index.py quart --version 26.4 --output build/264-quart.tsv
python tools/vanilla_index.py quart --version 26.4 --preset large --output build/264-large-quart.tsv
python tools/vanilla_index.py points --version 26.4 --preset large --output build/264-large-block.tsv
python tests/replay_compat.py "$LIB" --quart 26.4 build/264-quart.tsv
python tests/compare_vanilla.py "$LIB" 26.4 build/264-large-block.tsv --large
```

## One-block native seed search

AMD EPYC 9V74 cloud machine, one pinned logical core, GCC Release;
six rotated runs of the same 40,000 seeds at `(0,64,0)` in 26.3. The
`dlmopen` baseline uses a separate ELF namespace to ensure it really
calls the old path. All three modes gave checksum `1c8c4de27e30e411`.

| Native path | Median seeds/s | Paired median relative to original |
| --- | ---: | ---: |
| Original cubiomes-p point API | 19,917 | 1.00× |
| MineBiomes point API | 33,230 | 1.67× |
| MineBiomes bulk seed API | 34,016 | 1.71× |

See [raw paired data](compat-evidence/layered/native-seed-benchmark.tsv).
This measures a fixed one-block workload, not multi-core scaling, dense
viewer maps, .NET marshalling, or the user's desktop. The native batch
reuses the selected recipe and takes/returns arrays; it does not retain a
previous climate leaf across seeds. Generator initialization still
accounts for most of the new single-block cost in a separate pilot.

To repeat on Linux/glibc, build a clean Release copy of the base first:

```sh
cc -O3 -Icore tests/bench_seed_scan.c -Lbuild -lCubiomesProfile \
   -Wl,-rpath,"$PWD/build" -ldl -o build/bench_seed_scan
taskset -c 2 build/bench_seed_scan /absolute/path/to/base/libCubiomesProfile.so
```
