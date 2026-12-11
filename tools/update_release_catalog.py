"""Build the pinned exact-release catalog from Mojang launcher metadata."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import re
import urllib.parse
import urllib.request

OFFICIAL = "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json"
ROOT = Path(__file__).resolve().parents[1]


def version_key(name):
    if not re.fullmatch(r"[0-9]+\.[0-9]+(?:\.[0-9]+)?", name):
        raise ValueError(name)
    return tuple(map(int, (name + ".0").split(".")[:3]))


def candidate(name):
    major, minor, patch = version_key(name)
    if (major, minor, patch) == (26, 4, 0):
        return "26.4"
    if major == 26:
        return f"{major}.{minor}"
    if minor == 16:
        return "1.16.1" if patch <= 1 else "1.16"
    if minor == 19:
        return "1.19.2" if patch <= 2 else "1.19"
    if minor == 21:
        representative = 1 if patch <= 1 else 3 if patch <= 3 else max(
            index for index in (4, 5, 6, 9, 11) if index <= patch)
        return f"1.21.{representative}"
    return f"{major}.{minor}"


def overworld_mode(name):
    release = version_key(name)
    if release < (1, 15, 0):
        return "layer_2d"
    if release < (1, 18, 0):
        return "constant_column"
    if release < (1, 18, 2):
        return "climate_unclamped"
    return "climate_clamped"


def body(url):
    if urllib.parse.urlsplit(url).hostname not in {"piston-meta.mojang.com", "launchermeta.mojang.com"}:
        raise ValueError(f"not a Mojang metadata host: {url}")
    with urllib.request.urlopen(url, timeout=30) as f:
        return f.read()


def update(manifest_data, out_dir, cache):
    launcher = json.loads(manifest_data)
    versions = []
    for item in launcher["versions"]:
        if item["type"] != "release":
            continue
        name = item["id"]
        try:
            key = version_key(name)
        except ValueError:
            continue
        if (1, 7, 0) <= key <= (26, 4, 0):
            versions.append(item)
    versions.sort(key=lambda v: version_key(v["id"]))

    def metadata(entry):
        dest = cache / (entry["id"] + ".json") if cache else None
        data = dest.read_bytes() if dest and dest.is_file() else b""
        if hashlib.sha1(data).hexdigest() != entry["sha1"]:
            data = body(entry["url"])
            if hashlib.sha1(data).hexdigest() != entry["sha1"]:
                raise ValueError(f"metadata hash mismatch for {entry['id']}")
            if dest:
                dest.write_bytes(data)
        downloads = json.loads(data).get("downloads", {})
        server = downloads.get("server")
        result = {"id": entry["id"], "recipe": candidate(entry["id"]),
                  "overworldMode": overworld_mode(entry["id"]),
                  "launcherMetadataSha1": entry["sha1"], "server": server}
        if server:
            result["server"] = {k: server[k] for k in ("sha1", "size", "url")}
        return result

    groups = {"legacy": [], "modern": []}
    with ThreadPoolExecutor(max_workers=6) as pool:
        for result in pool.map(metadata, versions):
            era = "legacy" if version_key(result["id"]) < (1, 18, 0) else "modern"
            groups[era].append(result)
    for era, rows in groups.items():
        folder = out_dir / era
        folder.mkdir(parents=True, exist_ok=True)
        (folder / "releases.json").write_text(json.dumps({
            "source": OFFICIAL, "scope": "Java Edition stable releases", "family": era,
            "releases": rows,
        }, indent=2) + "\n")
    print("Catalog:", ", ".join(f"{len(v)} {k}" for k, v in groups.items()))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--manifest", type=Path, help="use a local copy of the official manifest")
    p.add_argument("--cache", type=Path, help="directory for SHA-1 verified version metadata")
    p.add_argument("--output", type=Path, default=ROOT / "version")
    args = p.parse_args()
    if args.cache:
        args.cache.mkdir(parents=True, exist_ok=True)
    update(args.manifest.read_bytes() if args.manifest else body(OFFICIAL), args.output, args.cache)
