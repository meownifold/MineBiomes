"""Compare native scale-1 single-point and batch endpoints with vanilla TSV."""
import argparse
import ctypes as C
from pathlib import Path

def main():
    p = argparse.ArgumentParser()
    p.add_argument("library", type=Path)
    p.add_argument("version")
    p.add_argument("oracle", type=Path)
    p.add_argument("--large", action="store_true")
    args = p.parse_args()
    large = int(args.large)
    lib = C.CDLL(str(args.library.resolve()))
    lib.cv_version_id.argtypes = [C.c_char_p]
    lib.cv_biome_at.argtypes = [C.c_int, C.c_uint64, *([C.c_int] * 5)]
    lib.cv_biome_name.argtypes = [C.c_int, C.c_int]
    lib.cv_biome_name.restype = C.c_char_p
    lib.cv_biomes.argtypes = [C.c_int, C.c_uint64, *([C.c_int] * 8), C.POINTER(C.c_int), C.c_int]
    mc = lib.cv_version_id(args.version.encode())
    if mc <= 0:
        raise ValueError(f"missing version {args.version}")
    rows = {}
    for line in args.oracle.read_text().splitlines():
        s, x, y, z, expected = line.split()
        rows[tuple(map(int, [s, x, y, z]))] = expected
    if not rows:
        raise ValueError("empty oracle")
    def name(i):
        result = lib.cv_biome_name(mc, i)
        return None if result is None else "minecraft:" + result.decode()
    for (s, x, y, z), expected in rows.items():
        got = name(lib.cv_biome_at(mc, s, 0, large, x, y, z))
        if got != expected:
            raise AssertionError((args.version, s, x, y, z, expected, got))
    ids = (C.c_int * 1024)()
    if lib.cv_biomes(mc, 8675309, 0, large, 1, 1456, 336, 0, 32, 32, ids, len(ids)) != 0:
        raise AssertionError("batch API failed")
    for i, value in enumerate(ids):
        point = (8675309, 1456 + i % 32, 0, 336 + i // 32)
        if name(value) != rows[point]:
            raise AssertionError((args.version, point, rows[point], name(value)))
    print(f"{args.version}: {len(rows)} block points matched vanilla; 1,024 also checked in batch")

if __name__ == "__main__":
    main()
