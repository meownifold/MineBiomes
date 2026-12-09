# Source and licenses

The profile loader, native biome profile implementation, examples and tests were extracted from the [CPU viewer at commit 5f108fc](https://github.com/meownifold/cubiomes-viewer/tree/5f108fccadbe3df0429857049208c6e12b76e735/winui). The project retains the viewer's [GPLv3 license](LICENSE).

The pinned cubiomes generator and the biome table exported from it retain the cubiomes copyright and MIT license. See [the generator license](cubiomes/LICENSE) and [the notice alongside the table](examples/tables/LICENSE).

The numeric climate parameter tree for the default 26.3 Overworld was extracted from Mojang's [Minecraft Java 26.3 server](https://www.minecraft.net/en-us/article/minecraft-java-edition-26-3). The server SHA-1 and the tree layout are recorded in [the generated header](native/biome_table_26_3.h).
