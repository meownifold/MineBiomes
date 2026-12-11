# Version recipes

[`registry.c`](registry.c) composes the backend seed recipe, climate
sampling policy, and biome index. It is a typed switch and small descriptors,
not a DLL loader or a generic JSON behavior language. Configuration can
still supply data to the separate compatibility API.

| Recipe family | Generation | Sampling | Judgment |
| --- | --- | --- | --- |
| Legacy 1.7.2–1.17.1 | Pinned categorical GenLayer | Legacy zoom; fixed Y=0 Voronoi from 1.15 for exact handles | Layer yields biome IDs |
| Early Modern | Pinned double-Perlin | 1.18/1.18.1 preserve unclamped depth; 1.18.2 rounds its folded weirdness and offset in FP32 without changing FP64 noise/Y-gradient | Pinned table |
| Later Modern through 26.2 | Pinned double-Perlin | Shared FP64 noise, spline and final quantization with the release's clamped gradient | Pinned table |
| 26.3 | Shared 26.3 mixed-precision kernel | Shared 26.3 sampler | Final JAR tree, closed intervals |
| 26.4 | Same as 26.3 | Same as 26.3 | Final JAR tree, half-open intervals |

For 26.4 the integer distance from a value at/above the upper bound is
`q - hi + 1`, not zero at `q == hi`. Singleton intervals keep their
original ordered endpoints in the data. Original subtree order is retained
because ties matter; the seventh axis is dropped only after the exporter
checks that every endpoint on that axis is zero.

Add a release ID and JAR SHA-1 to the appropriate release catalog, reuse
the closest **verified** recipe, and compare the three layer outputs
against the official reference before widening support. If only an index
changed, add its numeric data and a descriptor. If arithmetic changed,
add the smallest kernel or policy that can express it; don't force
arithmetic into user-editable JSON. Snapshots and Ancient are not in
the exact stable-release catalog. ABI family aliases remain distinct from
exact release handles.

To regenerate the checked-in 26.4 numeric tree:

```sh
python tools/vanilla_index.py index --version 26.4 --output /tmp/26.4.json
python tools/pack_overworld_index.py /tmp/26.4.json version/26.4/overworld.h
```

Use Java 25 for this exporter. It checks the Mojang JAR checksum and does
not distribute the JAR or require it at build time.
