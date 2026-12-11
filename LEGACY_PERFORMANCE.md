# Legacy Overworld block-plane optimization

Only exact 1.15–1.17.1 normal Overworld release paths at block scale change. One
shifted 4×4 tile shares eight Voronoi jitters; horizontally adjacent mixed tiles
reuse four of them. Uniform-label tiles need no distance calculations. A mixed
tile caches the squared X terms by column and the sum of the squared Z and Y
terms by row. Partial tiles are clipped in already shifted coordinates. The
existing layers, scale-4 path, pre-1.15, Modern, and old compatibility aliases
are untouched.

The prior MineBiomes implementation used integer distances. The new one uses
the corresponding Mojang server JAR's binary64 expression
`(z*z + y*y) + x*x`, no fused operations, in corner order XYZ bits 4/2/1 and
with a strict comparison. Integer equality is not necessarily binary64
equality: seed `-2492997386863441599` at `(-98915, 0, 131428)` selects lukewarm
ocean (45) in all eleven releases; the previous integer path incorrectly chose
ocean (0). The current native single-cell and dense APIs both return 45.
The all-equal shortcut does not expose a selected corner and is used only for
biome IDs, where the four X/Z labels apply to both Y planes.

## Verification

Fresh official JAR oracle, SHA-1 of each server and mapping pinned by Mojang's
manifest: 11,492 cells per release in 13 tiles, all 11 releases, 126,412
comparisons and zero mismatches. Includes the rounding tie, signed and odd
origins, clipped edges, thousands of mixed-biome cells, and world bounds. A
separate replay found one old implementation mismatch per release, exactly
the predicted tie. No Minecraft server listens on any port; the supplied
harness calls the vanilla biome methods directly. The existing 1.13–1.17.1
and 1.18–1.21.* saved JAR fixtures also replayed unchanged. Six CTests include
the exact tie, fixed Y, and split-vs-dense checks. The focused regression also
ran under AddressSanitizer (leak detector unavailable in the test sandbox).

Replay the new official results without network or Java:

```sh
python3 tools/legacy_plane_oracle.py --replay \
  --lib build/libCubiomesProfile.so --output compat-evidence/legacy-plane
```

## Throughput

Same Linux EPYC 9V74 VM, a single pinned CPU, GCC 14.2 Release -O3 with no
fast-math/FMA contraction for the relevant code. 96×256×256 native biome-ID
cells per timed round (96 tiles); no GUI or image conversion. Unmodified
[Cubitect e61f905](https://github.com/Cubitect/cubiomes/commit/e61f90580cbdd883214a8054670dacae655e59c0)
is the baseline used by Viewer. Results are median tiles/s:

| Release / workload | Cubitect Viewer allocation | Cubitect reuse | Prior MineBiomes | Tiled MineBiomes |
|---|---:|---:|---:|---:|
| 1.17.1 same seed, 3 launches × 4 rounds | 3293 | 3376 | 151 | 3474 |
| 1.15.2 four seeds, clipped origins | 3126 | 3151 | 151 | 3342 |
| 1.16.5 four seeds, clipped origins | 3047 | 3086 | 148 | 3073 |
| 1.17.1 four seeds, clipped origins | 3208 | 3139 | 154 | 3407 |

Prior and tiled MineBiomes return identical IDs over every timing workload
(6,291,456 cells per case). Cubitect returns different IDs on 5.96% of the
regular plane and 6.64% of the mixed plane, so report its raw rate as a
reference, not a same-output speedup ratio. The main before/after comparison
is about 23× for the same-seed case. The earlier public benchmark used a
different launch and measured 146 tiles/s for that old path.

Raw checksums, mismatch counts, wall- and CPU-time rates:
`compat-evidence/legacy-plane/benchmark.csv`. For `verify` rows the mismatch
count is against `mine-tiled`. Timed rows contain version, workload, mode,
round, tiles, wall seconds, CPU seconds, then both rates and checksum.

To rerun on Linux, build this source and the previously delivered source as
separate Release builds. The benchmark uses glibc's separate link namespace
so the two MineBiomes implementations cannot call each other's functions.

```sh
git clone https://github.com/Cubitect/cubiomes.git Cubitect-stock
git -C Cubitect-stock checkout e61f90580cbdd883214a8054670dacae655e59c0
cc -O3 -fwrapv -fno-fast-math -ffp-contract=off -fvisibility=hidden \
  -ICubitect-stock -Icore tests/bench_legacy_plane.c \
  Cubitect-stock/{noise,biomes,layers,biomenoise,generator,finders,util,quadbase}.c \
  -L"$PWD/build" -Wl,-rpath,"$PWD/build" -lCubiomesProfile -lm -ldl -o bench-legacy
taskset -c 2 ./bench-legacy /absolute/path/to/previous/libCubiomesProfile.so \
  1.17.1 96 4 regular
```

Change `regular` to `mixed` for the four-seed workload, and select a CPU
available on your machine. Timings are not a Windows or full-Viewer estimate.
