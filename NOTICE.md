# Source and licenses

MineBiomes is licensed under [GPLv3](LICENSE). The profile loader,
compatibility API, examples and tests build on the CPU viewer extraction
and [meownifold/cubiomes-p commit 3df0e9f](https://github.com/meownifold/cubiomes-p/commit/3df0e9f246bff626a0e0802383d88424f294d541).
The FP32 raw kernel and climate assembly are taken from that tested
implementation and split into generation and sampling.

The pinned Cubiomes source and its exported snapshot table retain the
Cubiomes copyright and MIT license. See [the generator license](cubiomes/LICENSE)
and [the snapshot-table notice](examples/tables/LICENSE).

The built-in 26.3/26.4 indexes are numeric interval, biome-ID, and traversal
data extracted and verified against the indicated Mojang server releases.
No Mojang server JAR, executable code or game media are included. The optional
exporters call the locally supplied or downloaded official JAR independently.
