"""Generate the numeric local 26.4 index, or an independent vanilla test oracle."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import urllib.request
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parent.parent
SHA1 = {
    "26.2": "823e2250d24b3ddac457a60c92a6a941943fcd6a",
    "26.3": "33680f5f2ac32864d6d7cf5e56a705fdb3e05f4c",
    "26.4": json.loads((ROOT / "version/26.4/version.json").read_text())["serverSha1"],
}


def edge_coordinates():
    """Adjacent quart runs through biome borders, the vertical clamps and the world border."""
    rows = []
    for x, y, z in [(-96, 15, 0), (272, 0, 88), (-8208, 3, -20757),
                    (-96, -16, 0), (7_499_801, -16, -7_499_995),
                    (-7_499_995, -15, 7_499_995), (-7_499_995, 79, -7_499_995)]:
        rows.extend((x + i, y, z) for i in range(192))
    for x, z in [(0, 0), (368, 88), (-7_499_995, 7_499_995), (7_499_995, -7_499_995)]:
        rows.extend((x, y, z) for y in (-18, -17, -16, -15, -14, 78, 79, 80, 81))
    return "".join(f"{x} {y} {z}\n" for x, y, z in rows)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("mode", choices=["index", "points", "quart", "edges"])
    p.add_argument("--version", default="26.4", choices=SHA1)
    p.add_argument("--java", default="java")
    p.add_argument("--jar", type=Path, help="official server JAR; download if absent")
    p.add_argument("--output", required=True, type=Path)
    p.add_argument("--preset", choices=["normal","large"], default="normal")
    args = p.parse_args()
    if args.version == "26.2" and (args.mode not in ("quart", "edges") or args.preset != "normal"):
        p.error("26.2 only supports the normal quart oracle here")
    if args.mode == "index" and args.preset != "normal":
        p.error("the exported tree is the shared stock Overworld index")
    out = args.output.resolve()
    java = str(Path(args.java).resolve()) if os.sep in args.java else args.java
    sha = SHA1[args.version]
    with tempfile.TemporaryDirectory(prefix="minebiomes-") as folder:
        work = Path(folder)
        jar = args.jar
        if jar is None:
            jar = work / "server.jar"
            with urllib.request.urlopen(f"https://piston-data.mojang.com/v1/objects/{sha}/server.jar",
                                        timeout=90) as result:
                jar.write_bytes(result.read())
        if hashlib.sha1(jar.read_bytes()).hexdigest() != sha:
            raise ValueError(f"not the pinned official {args.version} server JAR")
        with ZipFile(jar) as z:
            jars = [z.extract(n, work) for n in z.namelist()
                    if n.endswith(".jar") and n.startswith(("META-INF/libraries/", "META-INF/versions/"))]
        harness = "VanillaClimate26_2.java" if args.version == "26.2" else "VanillaOverworld.java"
        proc = subprocess.run([java, "-cp", os.pathsep.join(jars), str(ROOT / "tools" / harness),
                               args.mode, args.preset], cwd=folder, check=True, text=True,
                              input=edge_coordinates() if args.mode == "edges" else None,
                              stdout=subprocess.PIPE)
    marker = {"index":"MB_NODE ", "points":"MB_POINT ", "quart":"MB_CLIMATE ", "edges":"MB_CLIMATE "}[args.mode]
    rows = [line[len(marker):].split() for line in proc.stdout.splitlines() if line.startswith(marker)]
    if args.mode == "edges" and len(rows) != 10 * len(edge_coordinates().splitlines()):
        raise ValueError("Vanilla edge set is incomplete")
    if not rows:
        raise ValueError("Vanilla produced no rows")
    if args.mode == "index":
        ids = json.loads((ROOT / "version/26.4/biome_ids.json").read_text())
        nodes = [[int(e), -1 if b == "-" else ids[b], *map(int, bounds)] for e, b, *bounds in rows]
        out.write_text(json.dumps(nodes, separators=(",", ":")) + "\n")
    else:
        out.write_text("".join("\t".join(row) + "\n" for row in rows))
    print(f"{args.version}: {len(rows)} {args.mode} rows; official JAR SHA-1 verified")


if __name__ == "__main__":
    main()
