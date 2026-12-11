"""Replay saved official corpora or quart climate vectors against the current native library.
The original downloadable server JARs were SHA-1 verified by the exporters.
This replay needs no JAR or internet access.
"""
import argparse
import ctypes as C
import gzip
import hashlib
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
E = ROOT / "compat-evidence"
sys.path.insert(0, str(ROOT / "tools"))
from vanilla_legacy_early import native as early_native  # noqa: E402


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def configure(library):
    lib = C.CDLL(str(library.resolve()))
    lib.mb_release_id.argtypes = [C.c_char_p]
    lib.mb_release_name.argtypes = [C.c_int]
    lib.mb_release_name.restype = C.c_char_p
    lib.cv_biome_name.argtypes = [C.c_int, C.c_int]
    lib.cv_biome_name.restype = C.c_char_p
    lib.cv_biome_at.argtypes = [C.c_int, C.c_uint64] + [C.c_int]*5
    lib.cv_biomes.argtypes = [C.c_int, C.c_uint64] + [C.c_int]*8 + [C.POINTER(C.c_int), C.c_int]
    lib.mb_climate6.argtypes = [C.c_int, C.c_uint64] + [C.c_int]*5 + [C.POINTER(C.c_int64)]
    return lib


def named(lib, mc, biome):
    s = lib.cv_biome_name(mc, biome)
    return s.decode() if s else None


def collect_block(lib, version, rows):
    n, diff = 0, 0
    mc = lib.mb_release_id(version.encode())
    assert mc > 0, version
    for line in rows:
        seed, x, y, z, biome = line.split()
        n += 1
        actual = named(lib, mc, lib.cv_biome_at(mc, int(seed), 0, 0, int(x), int(y), int(z)))
        if actual != biome.removeprefix("minecraft:"):
            if diff < 4:
                print("MISMATCH", version, line, actual, flush=True)
            diff += 1
    return n, diff


def early(library):
    d = E / "legacy_early"
    order = json.loads((d / "sample-set.json").read_text())
    w, h = order["tile_dimensions"]
    rowset = [(int(seed), x, z, w, h) for seed in order["seeds"]
              for x, z in order["tile_northwest_xz"]]
    assert sha256("".join("%d\t%d\t%d\t%d\t%d\n" % row for row in rowset).encode()) == order["tile_input_sha256"]
    for p in sorted(d.glob("1.*.json")):
        j = json.loads(p.read_text())
        _, _, _, actual = early_native(library.resolve(), j["id"], rowset, False)
        assert len(actual) == j["testedCoordinateCount"]
        fingerprint = sha256("".join(f"{i}\n" for i in actual).encode())
        yield j["id"], len(actual), 0 if fingerprint == j["vanillaOutputSha256"] else 1


def late(lib):
    d = E / "legacy_late"
    manifest = json.loads((d / "report.json").read_text())
    data = (d / "samples.txt").read_bytes()
    assert sha256(data) == manifest["sample_set_sha256"]
    points = [tuple(map(int, l.split())) for l in data.splitlines()]
    out = (C.c_int*1)()
    for row in manifest["versions"]:
        v = row["version"]
        mc = lib.mb_release_id(v.encode())
        assert mc > 0, v
        sha = row["expected_sha256"]
        raw = (d / "expected" / f"{sha}.txt").read_bytes()
        assert sha256(raw) == sha
        expect = [int(i) for i in raw.split()]
        bad = 0
        for (seed, scale, x, y, z), biome in zip(points, expect, strict=True):
            status = lib.cv_biomes(mc, seed, 0, 0, scale, x, z, y, 1, 1, out, 1)
            bad += status != 0 or out[0] != biome
        yield v, len(expect), bad


def modern(lib, folder):
    d = E / folder
    for p in sorted(d.glob("*.json")):
        if not p.stem[0].isdigit(): continue
        j = json.loads(p.read_text())
        if folder == "modern_26":
            version, sha, filename = j["id"], j["oracle_tsv_sha256"], j["oracle_fixture"]
        else:
            version, sha = j["release"], j["expected_sha256"]
            filename = f"{sha}.txt.gz"
        raw = gzip.decompress((d / filename).read_bytes())
        assert sha256(raw) == sha, filename
        yield version, *collect_block(lib, version, raw.decode().splitlines())


def climate(lib, version, path, large, scale):
    stream = gzip.open(path, "rt") if path.suffix == ".gz" else path.open()
    mc = lib.mb_release_id(version.encode()) if not large else lib.cv_version_id(version.encode())
    assert mc > 0
    nc = nb = n = 0
    diffs = [0] * 6
    out = (C.c_int * 1)()
    climate = (C.c_int64 * 6)()
    with stream:
        for line in stream:
            t = line.split()
            if len(t) != 11:
                raise ValueError(f"Invalid climate reference row: {line}")
            seed, x, y, z = map(int, t[:4])
            ref = list(map(int, t[4:10]))
            assert not lib.mb_climate6(mc, seed, large, scale, x, y, z, climate)
            assert not lib.cv_biomes(mc, seed, 0, large, scale, x, z, scale*y, 1, 1, out, 1)
            got = list(climate)
            for i, (u, v) in enumerate(zip(got, ref)):
                diffs[i] += u != v
            if got != ref:
                nc += 1
                if nc <= 3: print("CLIMATE", version, seed, x, y, z, ref, got)
            biome = named(lib, mc, out[0])
            if biome != t[10].removeprefix("minecraft:"):
                nb += 1
                if nb <= 3: print("BIOME", version, seed, x, y, z, t[10], biome)
            n += 1
    coordinate = "quart" if scale == 4 else "block"
    print(f"{version}: {n} {coordinate} samples; {nc} climate points {diffs}; {nb} different biomes")
    return not n or nc != 0 or nb != 0


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("library", type=Path)
    mode = p.add_mutually_exclusive_group()
    mode.add_argument("--quart", nargs=2, metavar=("VERSION", "ORACLE"))
    mode.add_argument("--block-climate", nargs=2, metavar=("VERSION", "ORACLE"))
    p.add_argument("--large", action="store_true")
    a = p.parse_args()
    lib = configure(a.library)
    lib.cv_version_id.argtypes = [C.c_char_p]
    if a.quart or a.block_climate:
        version, fixture = a.quart or a.block_climate
        sys.exit(climate(lib, version, Path(fixture), a.large, 4 if a.quart else 1))
    if a.large:
        p.error("--large is valid only with a climate oracle")
    expected = {lib.mb_release_name(i).decode() for i in range(lib.mb_release_count())}
    covered = set()
    n = diffs = count = 0
    for group in (early(a.library), late(lib), modern(lib, "modern_18_21"), modern(lib, "modern_26")):
        for version, n0, diff in group:
            if version in covered or not n0:
                raise ValueError(f"Duplicate or empty official corpus: {version}")
            covered.add(version)
            print(f"{version}: {n0} comparisons, {diff} mismatches (early: by fingerprint)", flush=True)
            count += 1
            n += n0
            diffs += diff
    print(f"{count} releases, {n} comparisons, {diffs} mismatches")
    if covered != expected:
        raise ValueError(f"Release coverage differs from registry: {covered ^ expected}")
    sys.exit(bool(diffs) or count != 85 or n != 1039958)
