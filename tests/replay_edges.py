"""Verify the integrity, coverage and CPU/GPU parity of official edge samples."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import subprocess

from replay_compat import E, climate, collect_block, configure
from vanilla_index import edge_coordinates


def coverage(raw):
    rows = [line.split() for line in raw.splitlines()]
    expected = [tuple(map(int, line.split())) for line in edge_coordinates().splitlines()]
    seeds = set()
    for i in range(0, len(rows), len(expected)):
        chunk = rows[i:i+len(expected)]
        seeds.add(chunk[0][0])
        if any(r[0] != chunk[0][0] for r in chunk) or [
            tuple(map(int, r[1:4])) for r in chunk
        ] != expected:
            raise ValueError("Unexpected seed or coordinate order")
    if len(seeds) != 10 or len(rows) != len(expected) * 10:
        raise ValueError("Expected all ten seeds")
    transitions = sum(
        a[0] == b[0] and a[2:4] == b[2:4] and int(a[1]) + 1 == int(b[1]) and a[-1] != b[-1]
        for a, b in zip(rows, rows[1:])
    )
    return dict(sha256=hashlib.sha256(raw).hexdigest(), rows=len(rows),
                at_floor=sum(int(r[2]) == -16 for r in rows),
                near_border=sum(max(abs(int(r[1])), abs(int(r[3]))) > 7_400_000 for r in rows),
                biome_transitions=transitions)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    engine = parser.add_mutually_exclusive_group(required=True)
    engine.add_argument("--cpu", type=Path, help="CubiomesProfile shared library")
    engine.add_argument("--gpu", type=Path, help="official_points executable")
    engine.add_argument("--pack", type=Path, help="Rebuild the quart fixtures from fresh official edge TSVs")
    args = parser.parse_args()
    library = configure(args.cpu) if args.cpu else None
    folder = E / "edges"
    manifest = {} if args.pack else json.loads((folder / "manifest.json").read_text())
    total = transitions = 0
    failures = 0
    for version, preset in [("26.2", "normal"), ("26.3", "normal"), ("26.3", "large"),
                            ("26.4", "normal"), ("26.4", "large")]:
        name = f"{version}-{preset}.tsv"
        path = folder / (name + ".gz")
        raw = (args.pack / name).read_bytes().replace(b"\r\n", b"\n") if args.pack else gzip.decompress(path.read_bytes())
        stats = coverage(raw)
        if args.pack:
            manifest[name] = stats
        if stats != manifest[name] or not min(stats["at_floor"], stats["near_border"], stats["biome_transitions"]):
            raise ValueError(f"Checksum or coverage mismatch in {name}")
        total += stats["rows"]
        transitions += stats["biome_transitions"]
        if args.pack:
            continue
        if library:
            failures += climate(library, version, path, preset == "large", 4)
        else:
            command = [args.gpu.resolve(), version, preset, "-"]
            failures += subprocess.run(command, input=raw).returncode != 0
    if args.pack:
        # Validate all inputs before modifying any of the saved fixtures.
        for name in manifest:
            raw = (args.pack / name).read_bytes().replace(b"\r\n", b"\n")
            (folder / (name + ".gz")).write_bytes(gzip.compress(raw, compresslevel=9, mtime=0))
        (folder / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    if library:
        blocks = gzip.decompress((folder / "1.20.6-block.tsv.gz").read_bytes())
        if hashlib.sha256(blocks).hexdigest() != "d112e5e878fad216baec741bd7990b78550cbd2d59fea17b2354d84a2fcc7f40":
            raise ValueError("Changed 1.20.6 block fixture")
        n, errors = collect_block(library, "1.20.6", blocks.decode().splitlines())
        failures += int(n != 1044 or errors != 0)
        print(f"1.20.6: {n} targeted block samples, {errors} mismatches")
    print(f"{total} quart samples, {transitions} adjacent biome transitions, {failures} failed groups")
    return int(failures != 0)


if __name__ == "__main__":
    raise SystemExit(main())
