# MineBiomes with a Cubiomes drop-in build

The exported `cubiomes/` directory is a self-contained replacement for Cubitect
[Cubiomes e61f905](https://github.com/Cubitect/cubiomes/commit/e61f90580cbdd883214a8054670dacae655e59c0),
the exact version locked by Cubiomes Viewer 4.1.2. Its original public
headers, numeric versions, C types and linker entry points are unchanged.
No private generator pointers, global caches, or per-application shims.

### Generate the drop-in from a Git checkout

```sh
git clone https://github.com/Cubitect/cubiomes.git /tmp/cubitect-stock
git -C /tmp/cubitect-stock checkout --detach e61f90580cbdd883214a8054670dacae655e59c0
python3 tools/export_cubitect_compat.py /tmp/cubitect-stock /tmp/minebiomes-drop-in/cubiomes
```

The export path must not already exist. Use the exported directory below, not
MineBiomes' internal `vendor/cubiomes` generator.

### Use the existing integration

- **Cubiomes Viewer / projects vendoring Cubiomes:** replace the
  project's `cubiomes/` directory with the one in this bundle, clean the
  old build, then build the application normally. Keep the application's
  own source and `.pro` unchanged. `make -C cubiomes release` produces
  `libcubiomes.a`, as in upstream's makefile.
- **Existing CMake integration:** continue using `add_subdirectory(cubiomes)`
  and the `cubiomes` or `cubiomes_static` targets. Linux outputs
  `libcubiomes.so` and `libcubiomes_static.a` like upstream CMake.
- **Linux applications dynamically linked against the matched upstream
  build:** the shared library keeps the same symbols and declarations. Test
  at the existing library search path. The Linux x86-64 test used a binary
  built against stock and substituted only the `.so`. This is not a guarantee
  across different upstream pins, compiler ABIs, architectures or platforms.
  Statically linked applications always need to relink. No Windows binary
  replacement was tested.

### Which behaviors change?

For the stock normal Overworld layer stack in 1.15–1.17.1, scale-1
`genBiomes` and `getBiomeAt` use MineBiomes' tiled Legacy zoom, preserving
the fixed Y and output volume layout. The full, non-approximate Modern
Overworld sampler with `sample_flags == 0` uses MineBiomes' climate
arithmetic with the original lookup tables and retained-leaf behavior.
The same generation state and existing caches are reused. Original
specialized flags, coarse previews, Legacy custom stacks / Large Biomes,
raw low-level Layer routines, Nether/End and the structure API retain the
upstream code paths. Biome-dependent callers may of course see corrected
biome IDs.

This compatibility surface deliberately keeps the stock version enum:
**26.3 and 26.4 do not appear in applications that use only the old enum.**
The native MineBiomes source still supports them via the native
`cv_*`/`mb_*` API and CLI. These are two front doors to shared
implementation code, not a promise that the entire native API fits the
stock `Generator` layout. `tools/export_cubitect_compat.py` in a Git checkout (`MineBiomes/tools/export_cubitect_compat.py` in the bundle)
regenerates the standalone source tree from a clean pinned upstream
checkout. The corrected arithmetic lives in shared private headers and
the exporter copies those exact headers into the standalone tree.

### Verified

- All original public headers are byte-identical. All 168 defined
  dynamic symbol names matched the stock build. The same C++ consumer
  binary worked with each library, and C++ statically relinked with the
  stock headers. The Legacy lookup and cuboidal fill returned official
  biome 45 rather than 0 for the tie case. The Modern 1.21.3 witness
  returned forest rather than dripstone caves. A structure-position
  and a Nether query gave the same results as stock.
- Rebuilt Cubiomes Viewer **4.1.2** at `3acc863` with no changes
  outside its library directory. Its actual qmake/Makefile compiled and
  linked the replacement; `--version` ran, and the headless search ran
  an upstream preset through a three-seed list and completed.
- 45,968 Legacy plane comparisons (four matched versions) and 7,392
  Modern block comparisons (seven matched versions), plus a known
  Modern boundary, matched the stored SHA-pinned Mojang JAR outputs.
  This is sample verification, not every operation in the stock API
  or every possible world. All six native MineBiomes CTests still pass.

The source bundle contains no executable libraries or Mojang JARs. For the runtime substitution and fixture reproducer see
`compat-checks/README.md`.
