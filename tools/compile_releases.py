"""Compile pinned exact release metadata independently of engine IDs."""
import argparse
import json
from pathlib import Path
import re


def key(name):
    if not re.fullmatch(r"[0-9]+\.[0-9]+(?:\.[0-9]+)?", name):
        raise ValueError(f"invalid release id: {name}")
    return tuple(map(int, (name + ".0").split(".")[:3]))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("output", type=Path)
    p.add_argument("catalogs", type=Path, nargs="+")
    args = p.parse_args()
    lines = ["/* Generated from exact release catalogs. */", "static const MbReleaseEntry releases[] = {"]
    seen = set()
    for path in args.catalogs:
        config = json.loads(path.read_text())
        family = config["family"]
        for info in config["releases"]:
            name, recipe = info["id"], info["recipe"]
            if not (1, 7, 0) <= key(name) <= (26, 4, 0) or name in seen:
                raise ValueError(f"out of scope or duplicate release: {name}")
            if family != ("legacy" if key(name) < (1, 18, 0) else "modern"):
                raise ValueError(f"wrong release family for {name}")
            if not (1, 7, 0) <= key(recipe) <= (26, 4, 0):
                raise ValueError(f"invalid engine recipe: {recipe}")
            seen.add(name)
            server = info["server"]
            if server is None:
                sha = "NULL"
            else:
                if not re.fullmatch(r"[0-9a-f]{40}", server["sha1"]):
                    raise ValueError(f"invalid SHA-1 for {name}")
                sha = f'"{server["sha1"]}"'
            mode = info["overworldMode"]
            if mode not in {"layer_2d", "constant_column", "climate_unclamped", "climate_clamped"}:
                raise ValueError(f"invalid Overworld mode for {name}")
            lines.append(f'    {{"{name}", "{recipe}", {sha}, MB_RELEASE_{family.upper()}, MB_OW_{mode.upper()}}},')
    lines.append("};")
    args.output.write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
