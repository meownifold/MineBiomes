"""Pack a SHA-verified vanilla_index.py export in stable preorder, without a JAR at build time."""

import argparse
import json
from pathlib import Path


def pack(rows):
    if not 1 <= len(rows) < 0xff00:
        raise ValueError("tree size exceeds packed format")
    pairs, nodes, parents = {}, [], []
    for i, row in enumerate(rows):
        if len(row) != 14 or not all(type(x) is int for x in row):
            raise ValueError(f"invalid node {i}")
        end, biome, *bounds = row
        while parents and parents[-1][0] == i:
            parents.pop()
        if not i < end <= (parents[-1][0] if parents else len(rows)):
            raise ValueError(f"invalid subtree {i}")
        if not parents and (i != 0 or end != len(rows)):
            raise ValueError("expected one root")
        if (biome == -1) != (end != i+1) or not -1 <= biome <= 255:
            raise ValueError(f"invalid biome {i}")
        node = (end if biome == -1 else 0xff00 | biome) << 48
        for axis in range(6):
            j = 2*axis
            lo, hi = bounds[j:j+2]
            if not -32768 <= lo <= hi <= 32767:
                raise ValueError(f"invalid interval {i}")
            if parents and not parents[-1][1][j] <= lo <= hi <= parents[-1][1][j+1]:
                raise ValueError(f"noncontained interval {i}")
            index = pairs.setdefault((lo, hi), len(pairs))
            if index > 255:
                raise ValueError("too many distinct intervals")
            node |= index << (8*axis)
        if biome == -1:
            parents.append((end, bounds))
        nodes.append(node)
    return list(pairs), nodes


def header(pairs, nodes):
    yield "/* Numeric 26.4 final Overworld tree from SHA-verified VanillaOverworld export."
    yield " * Official server SHA-1: 61082a6d523bb729ae1e775a0c3c74bdee576c27."
    yield " * Rebuild with tools/vanilla_index.py and tools/pack_overworld_index.py. */"
    yield "static const int release264_parameters[] = {"
    for i in range(0, len(pairs), 6):
        yield "    " + ", ".join(f"{lo}, {hi}" for lo, hi in pairs[i:i+6]) + ","
    yield "};"
    yield "static const uint64_t release264_nodes[] = {"
    for i in range(0, len(nodes), 4):
        yield "    " + ", ".join(f"UINT64_C(0x{x:016x})" for x in nodes[i:i+4]) + ","
    yield "};"


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("export", type=Path)
    p.add_argument("output", type=Path)
    args = p.parse_args()
    args.output.write_text("\n".join(header(*pack(json.loads(args.export.read_text())))) + "\n")
