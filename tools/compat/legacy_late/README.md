# Vanilla biome oracle: 1.13–1.17.1

Use the repository-root driver `tools/vanilla_legacy_late.py` (`--help` lists
paths and options). Run the old releases with Java 8, and 1.17/1.17.1 with
Java 17. The sampler is compiled targeting Java 8. Use an empty cache or an
existing SHA-1-valid cache; run in an isolated environment for old game JARs.
No game bytecode, third-party mappings, or libraries are bundled.

* Official launcher metadata pins each server JAR and its optional mapping.
  One JVM per release calls vanilla bootstrap and the normal Overworld Layer
  factory. 1.13–1.14.3 predate official Mojang mappings; the harness provides
  seven explicit, release-specific binary-name pairs. Later names come from
  the corresponding official mappings.
* For 1.13 the probe reads an actual local rectangle of a vanilla layer;
  1.14 onward exposes its numeric LazyArea sampler. Pre-1.15 factories return
  separate biome and Voronoi layers. From 1.15 through 1.17.1, block lookup
  calls the vanilla seed hash and its Overworld constant-column zoomer; the
  callback's winning quart is looked up in that same JAR's default biome layer.
* The same four seeds are used across releases. The 524 default-Overworld
  sampled locations per release span both sides of the origin, negative and
  positive seeds, near-world-limit locations, ordinary and rare biome
  transitions, and varied in-world heights. The set includes both quarter
  scale and block scale. Two of its 8×8 regions are also compared as complete
  native maps to check ordering and boundaries.
* The release-specific status and Mojang hashes are in
  `compat-evidence/legacy_late/report.json`. The shared coordinate set plus
  per-output-hash ID snapshots allow an **offline replay**:
  `python tools/vanilla_legacy_late.py --lib build-compat/libCubiomesProfile.so --replay`.
  Neither a matching fixture nor a matching family recipe proves global parity.
  No terrain heights, structures, other dimensions, world upgrades, modded
  settings or large biomes are tested by this suite.
