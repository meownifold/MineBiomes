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


def main():
    p = argparse.ArgumentParser()
    p.add_argument("mode", choices=["index", "points", "quart"])
    p.add_argument("--version", default="26.4", choices=SHA1)
    p.add_argument("--java", default="java")
    p.add_argument("--jar", type=Path, help="official server JAR; download if absent")
    p.add_argument("--output", required=True, type=Path)
    p.add_argument("--preset", choices=["normal","large"], default="normal")
    args = p.parse_args()
    if args.version == "26.2" and (args.mode != "quart" or args.preset != "normal"):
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
                               args.mode, args.preset], cwd=folder, check=True, text=True, stdout=subprocess.PIPE)
    marker = {"index":"MB_NODE ", "points":"MB_POINT ", "quart":"MB_CLIMATE "}[args.mode]
    rows = [line[len(marker):].split() for line in proc.stdout.splitlines() if line.startswith(marker)]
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
