# Source and licenses

MineBiomes is licensed under [GPLv3](LICENSE). The profile loader,
compatibility API, examples and tests build on the CPU viewer extraction
and [meownifold/cubiomes-p commit 3df0e9f](https://github.com/meownifold/MineBiomes/commit/3df0e9f246bff626a0e0802383d88424f294d541).
The FP32 raw kernel and climate assembly are taken from that tested
implementation and split into generation and sampling.

The pinned Cubiomes source and its exported snapshot table retain the
Cubiomes copyright and MIT license. See [the generator license](vendor/cubiomes/LICENSE)
and [the snapshot-table notice](examples/tables/LICENSE).

`vendor/cubiomes` contains the C sources, headers and license from
`meownifold/cubiomes` at `ff1918ebe6e843d01b1be4371876123ee02827b5`.
This is the [xpple fork](https://github.com/xpple/cubiomes) at
`4f04235f3` plus the two corrected child offsets in `tables/btree262.h`.
The snapshot omits tests, build files, documentation and loot tables.
The generator, structure helpers, version tables and license travel together.

The built-in 26.3/26.4 indexes are numeric interval, biome-ID, and traversal
data extracted and verified against the indicated Mojang server releases.
No Mojang server JAR, executable code or game media are included. The optional
exporters call the locally supplied or downloaded official JAR independently.
