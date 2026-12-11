# Exact Java-release verification

The [matrix](matrix.csv) records official Mojang launcher release IDs,
SHA-1 for the server JAR, the MineBiomes recipe, and comparisons against
the exact-release API. Every row refers to a separate download/validated
archive, not just an alias compared with a neighboring version.

| Releases | Era | JARs | Comparisons | Mismatches |
| --- | --- | ---: | ---: | ---: |
| 1.7.2–1.12.2 | Legacy | 33 | 979,968 | 0 |
| 1.13–1.17.1 | Legacy | 19 | 9,956 | 0 |
| 1.18–1.21.11 | Modern | 27 | 28,512 | 0 |
| 26.1–26.4 | Modern | 6 | 21,522 | 0 |
| **Total** | | **85** | **1,039,958** | **0** |

The table counts repeated comparisons across versions. Some source
coordinates overlap, and the select batch rechecks are not included in
the total. Tests target the default normal Overworld biome query, not
structures, terrain blocks, other dimensions, custom world presets,
an existing world after upgrade, or mathematical equivalence of the
whole seed space. The compatibility API retains separate semantics for
the old approximate engine-family queries.

The official JAR tests found two differences that simple aliasing missed:
- For exact 1.15–1.17 releases, block-scale queries use the original
  constant-column Overworld zoomer: fuzzy Voronoi with Y fixed at 0
  over the quart biome layer. 1.14 and earlier stay on their 2-D layer.
- The modern climate depth gradient clamps its input quart Y to -16..80
  from 1.18.2 on. 1.18 and 1.18.1 use their older unclamped sampler.
  Keep Voronoi selection separate from the clamp.

Build the module and native tests per [the main README](../README.md), then
use each runner from the project root with a cache outside the repository.
Java 8/17/25 refer to JDK installations. Paths below are examples:

```sh
LIB="$PWD/build/libCubiomesProfile.so"
python tools/vanilla_legacy_early.py --cache /tmp/mb-legacy-early --jdk /path/to/jdk8 --library "$LIB" --out compat-evidence/legacy_early
python tools/vanilla_legacy_late.py --cache /tmp/mb-legacy-late --java8 /path/to/jdk8/bin/java --java17 /path/to/jdk17/bin/java --javac /path/to/jdk8/bin/javac --lib "$LIB"
python tools/vanilla_modern_18_21.py --cache /tmp/mb-modern --java /path/to/jdk21/bin/java --javac /path/to/jdk21/bin/javac --native "$LIB"
python tools/vanilla_modern_26.py --cache /tmp/mb-26 --java /path/to/jdk25/bin/java --lib "$LIB" --out compat-evidence/modern_26
python tools/summarize_compat.py
```

Each runner checks the official file hash before running the game's
biome generator. Server JARs and game assets are not redistributed.
