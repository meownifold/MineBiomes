# Official boundary checks

These are observations from the server's built-in Overworld sampler. Each
quart row holds one signed seed, X Y Z in quarts, six quantized climate
values in 1/10,000 units and the namespaced biome. A quart is four blocks.
The ten seeds in each export cover 1,380 ordered positions apiece.

| Release and preset | Rows | Y = −64 blocks | Near world border | Adjacent biome changes |
| --- | ---: | ---: | ---: | ---: |
| 26.2-normal | 13800 | 3880 | 5940 | 639 |
| 26.3-large | 13800 | 3880 | 5940 | 326 |
| 26.3-normal | 13800 | 3880 | 5940 | 643 |
| 26.4-large | 13800 | 3880 | 5940 | 327 |
| 26.4-normal | 13800 | 3880 | 5940 | 659 |

The last three columns can overlap. Adjacent changes count consecutive
samples on a fixed X transect with equal seed, Y and Z. The border check
requires an absolute X or Z greater than 7,400,000 quarts. Some samples
extend just outside the vertical build interval to test gradient clamping.

The separate `1.20.6-block.tsv.gz` file contains 1,044 signed seed, block
X Y Z and biome observations. Of these, 1,043 are at (−29,999,980, −64,
29,999,980) and one is at (1,472, 0, 352). The inputs were selected where
the 1.20.6 CPU implementation differed from Cubitect e61f905. The official
1.20.6 server selected the expected biome independently for every input.
This deliberately difficult subset cannot estimate a population error rate.
Its uncompressed SHA-256 is
`d112e5e878fad216baec741bd7990b78550cbd2d59fea17b2354d84a2fcc7f40`.
See `tests/verify_comparison.py` in MineBiomes-CUDA for reproduction.

## Regeneration

Run the following in the MineBiomes checkout with Java 25 and Python 3.10+
available. Use the matching official server file for each version. The
exporter checks its digest. Store JARs outside the repository.

```sh
python tools/vanilla_index.py edges --version 26.2 --preset normal --jar /data/26.2.jar --output /data/26.2-normal.tsv
python tools/vanilla_index.py edges --version 26.3 --preset normal --jar /data/26.3.jar --output /data/26.3-normal.tsv
python tools/vanilla_index.py edges --version 26.3 --preset large --jar /data/26.3.jar --output /data/26.3-large.tsv
python tools/vanilla_index.py edges --version 26.4 --preset normal --jar /data/26.4.jar --output /data/26.4-normal.tsv
python tools/vanilla_index.py edges --version 26.4 --preset large --jar /data/26.4.jar --output /data/26.4-large.tsv
python tests/replay_edges.py --pack /data
```

The last command replaces the five quart archives and their manifest.
Review digest changes before accepting new data. Normal test runs only
read the archives. They never derive expected results from either backend.
