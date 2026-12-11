#!/usr/bin/env python3
"""Verify default Overworld biome IDs against the exact Mojang server JAR (1.13--1.17.1).

From the repository root:
  python tools/vanilla_legacy_late.py --lib build-compat/libCubiomesProfile.so \
       --java8 /opt/jdk8/bin/java --java17 /opt/jdk17/bin/java --javac /opt/jdk8/bin/javac
The upstream launcher manifest is read via HTTPS unless --manifest is supplied.
Artifacts are verified against each entry's SHA-1, used privately, and not distributed.
"""
import argparse
import concurrent.futures as cf
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import random
import re
import subprocess
import tempfile
import urllib.request

ROOT = Path(__file__).resolve().parent.parent
MANIFEST = "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json"
PACKAGE = ROOT / "tools/compat/legacy_late"
EVIDENCE = ROOT / "compat-evidence/legacy_late"

# These seven pre-official-mappings pairs are release-specific binary symbols for
# Layers and Bootstrap, identified from the class signatures and world settings.
# The remainder are resolved using Mojang's own per-release server_mappings.
EARLY = {
    "1.13": ("bzp", "pf", "c"), "1.13.1": ("bzx", "pf", "c"),
    "1.13.2": ("bzy", "pf", "c"), "1.14": ("clz", "qu", "a"),
    "1.14.1": ("cmb", "qu", "a"), "1.14.2": ("cmb", "qu", "a"),
    "1.14.3": ("cmf", "qv", "a"),
}


def read_url(url):
    with urllib.request.urlopen(url, timeout=120) as response:
        return response.read()


def verified(path, url, sha1):
    data = path.read_bytes() if path.is_file() else None
    if data is None or hashlib.sha1(data).hexdigest() != sha1:
        data = read_url(url)
        if hashlib.sha1(data).hexdigest() != sha1:
            raise ValueError("Mojang SHA-1 mismatch for " + url)
        path.write_bytes(data)
    return data


def arguments(release, mappings):
    if release in EARLY:
        return [*EARLY[release], "-", "-", "-", "-", "-"]
    sections = {}
    for ln in mappings.splitlines():
        if ln.endswith(":") and " -> " in ln and not ln.startswith(" "):
            name, obf = ln[:-1].split(" -> ")
            sections[name] = (obf, [])
        elif ln.startswith(" "):
            sections[name][1].append(ln)
    def symbol(name):
        return sections["net.minecraft." + name][0]
    def member(name, sig):
        lines = [ln for ln in sections["net.minecraft."+name][1] if sig+" -> " in ln]
        if len(lines) != 1:
            raise ValueError(f"Ambiguous or missing {name} {sig}")
        return lines[0].rsplit(" -> ", 1)[1]
    shared = "SharedConstants"
    has_detect = "net.minecraft."+shared in sections and any(
        "tryDetectVersion() ->" in ln for ln in sections["net.minecraft."+shared][1])
    detect = [symbol(shared), member(shared, "tryDetectVersion()")] if has_detect else ["-","-"]
    base = [symbol("world.level.newbiome.layer.Layers"), symbol("server.Bootstrap"),
            member("server.Bootstrap","bootStrap()"), *detect]
    if release.startswith("1.14"):
        return [*base, "-", "-", "-"]
    holder = "world.level.storage.LevelData" if release.startswith("1.15") else "world.level.biome.BiomeManager"
    return [*base, symbol("world.level.biome.FuzzyOffsetConstantColumnBiomeZoomer"),
            symbol(holder), member(holder, "obfuscateSeed(long)")]


# (seed, scale, x, block_y, z, width, height). The block tile crosses a
# confirmed pre-fix beach/plains mismatch. The quart tile traverses jungle.
TILES = ((0, 1, -95015, 64, 627, 8, 8), (8675309, 4, -339, 64, 975, 8, 8))

def samples():
    rng = random.Random(1301701)
    anchors = [(0, 0), (-1, 1), (1, -1), (15, 16), (-16, -17), (128, -128),
               (-257, 256), (1783, -1927), (499999, -499999), (-7499990, 7499990)]
    anchors += [(rng.randrange(-50000, 50001), rng.randrange(-50000, 50001)) for _ in range(38)]
    for seed in (0, -1, 8675309, -7046029254386353131):
        for i, (x, z) in enumerate(anchors):
            y = (0, 64, 127, 255)[i % 4]
            yield seed, 4, x, y, z
            yield seed, 1, 4*x + (i % 4), y, 4*z + ((i//4) % 4)
    # Common real transitions (1.13 -> 1.14) found by a separate scan, then
    # sampled in every actual release JAR; these are not assumed output IDs.
    for seed, x, z in ((8675309,-335,979),(8675309,-349,985),(-1,-966,-834),
                       (-1,-986,-831),(-7046029254386353131,-18,276),
                       (-7046029254386353131,-2,284)):
        yield seed, 4, x, 64, z
        yield seed, 1, 4*x+1, 64, 4*z+2
    for seed, scale, x, y, z, width, height in TILES:
        for dz in range(height):
            for dx in range(width):
                yield seed, scale, x+dx, y, z+dz


def lib_init(path):
    lib = C.CDLL(str(path))
    lib.mb_release_id.argtypes = [C.c_char_p]
    lib.cv_biomes.argtypes = [C.c_int, C.c_uint64] + [C.c_int]*8 + [C.POINTER(C.c_int), C.c_int]
    return lib


def compare(lib, version, rows, oracle):
    release = lib.mb_release_id(version.encode())
    if not release: raise ValueError(f"No exact native release ID for {version}")
    diffs = []
    for i, ((seed, scale, x, y, z), expected) in enumerate(zip(rows, oracle)):
        got = C.c_int(-1)
        rc = lib.cv_biomes(release, seed, 0, 0, scale, x, z, y, 1, 1, C.byref(got), 1)
        if rc or got.value != expected:
            diffs.append({"row":i,"seed":str(seed),"scale":scale,"x":x,"y":y,"z":z,
                          "vanilla":expected,"native":got.value,"native_status":rc})
    return diffs


def compare_batches(lib, v, rows, oracle):
    release_id = lib.mb_release_id(v.encode())
    batch_diffs = []
    off = len(rows)-sum(t[5]*t[6] for t in TILES)
    for seed, scale, x, y, z, width, height in TILES:
        n = width*height; got = (C.c_int*n)()
        rc = lib.cv_biomes(release_id,seed,0,0,scale,x,z,y,width,height,got,n)
        if rc: raise RuntimeError(f"Native tile returned {rc}")
        for i in range(n):
            if got[i] != oracle[off+i]:
                batch_diffs.append({"row":off+i,"native":got[i],"vanilla":oracle[off+i]})
        off += n
    return batch_diffs

def run_one(entry, args, rows, raw_input, classes, lib):
    v = entry["id"]; folder = args.cache / v; folder.mkdir(parents=True, exist_ok=True)
    meta = json.loads(verified(folder/"meta.json",entry["url"],entry["sha1"]))
    d = meta["downloads"]; server = d["server"]
    verified(folder/"server.jar", server["url"], server["sha1"])
    mp = d.get("server_mappings")
    mappings = verified(folder/"mappings.txt",mp["url"],mp["sha1"]).decode() if mp else None
    java = args.java17 if v.startswith("1.17") else args.java8
    cmd = [java, "-Xmx384m", "-XX:ActiveProcessorCount=2", "-Dlog4j2.formatMsgNoLookups=true",
           "-cp", os.pathsep.join(map(str,[classes, folder/"server.jar"])), "LateBiomeProbe",
           *arguments(v, mappings)]
    proc = subprocess.run(cmd, input=raw_input, text=True, capture_output=True, cwd=folder, timeout=240)
    if proc.returncode:
        raise RuntimeError((proc.stdout+"\n"+proc.stderr)[-4000:])
    oracle = [int(line[3:]) for line in proc.stdout.splitlines() if re.fullmatch(r"MB [0-9]+",line)]
    if len(oracle)!=len(rows): raise ValueError(f"Expected {len(rows)} samples; got {len(oracle)}")
    diffs = compare(lib, v, rows, oracle)
    batch_diffs = compare_batches(lib, v, rows, oracle)
    expected = "".join(f"{i}\n" for i in oracle).encode()
    digest = hashlib.sha256(expected).hexdigest()
    (args.output/"expected"/(digest+".txt")).write_bytes(expected)
    return {"version":v,"native_lookup":v,"server_sha1":server["sha1"],"metadata_sha1":entry["sha1"],
            "server_url":server["url"],"server_mappings_sha1":mp["sha1"] if mp else None,
            "status":"mismatch" if (diffs or batch_diffs) else "sampled-match","samples":len(rows),
            "scale_4":sum(r[1]==4 for r in rows),"scale_1":sum(r[1]==1 for r in rows),
            "different_vanilla_biome_ids":len(set(oracle)),"expected_sha256":digest,
            "mismatches":len(diffs),"first_mismatches":diffs[:12],
            "native_rectangle_samples_rechecked":sum(t[5]*t[6] for t in TILES),
            "batch_mismatches":len(batch_diffs),"first_rectangle_mismatches":batch_diffs[:12]}


def replay(args):
    report=json.loads((args.output/"report.json").read_text())
    raw=(args.output/"samples.txt").read_bytes()
    if hashlib.sha256(raw).hexdigest()!=report["sample_set_sha256"]:
        raise ValueError("Changed coordinate fixture")
    rows=[tuple(map(int,line.split())) for line in raw.splitlines()]
    lib=lib_init(args.lib.resolve())
    bad=0
    for r in report["versions"]:
        v=r["version"]; digest=r["expected_sha256"]
        expected=(args.output/"expected"/(digest+".txt")).read_bytes()
        if hashlib.sha256(expected).hexdigest()!=digest: raise ValueError(f"{v}: changed oracle")
        oracle=list(map(int,expected.split()))
        if len(oracle)!=len(rows): raise ValueError(f"{v}: incomplete oracle")
        d=compare(lib,v,rows,oracle); b=compare_batches(lib,v,rows,oracle)
        print(f"{v}: {len(rows)} points, {len(d)} mismatches; {len(b)} batch mismatches")
        bad += bool(d or b)
    return int(bool(bad))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cache",type=Path,default=Path.home()/".cache/minebiomes/legacy-late")
    p.add_argument("--output",type=Path,default=EVIDENCE)
    p.add_argument("--lib",type=Path,required=True)
    p.add_argument("--manifest",type=Path)
    p.add_argument("--java8",default="java"); p.add_argument("--java17",default="java")
    p.add_argument("--javac",default="javac",help="Java 8+ compiler; target Java 8 bytecode")
    p.add_argument("--replay", action="store_true", help="Check the shipped oracle outputs against --lib; no network or JVM")
    p.add_argument("--jobs",type=int,default=2)
    args=p.parse_args()
    args.cache=args.cache.resolve();args.output=args.output.resolve()
    args.java8=str(Path(args.java8).resolve()) if os.sep in args.java8 else args.java8
    args.java17=str(Path(args.java17).resolve()) if os.sep in args.java17 else args.java17
    if args.replay: return replay(args)
    args.cache.mkdir(parents=True,exist_ok=True); (args.output/"expected").mkdir(parents=True,exist_ok=True)
    entries=json.loads(args.manifest.read_bytes() if args.manifest else read_url(MANIFEST))["versions"]
    targets=sorted((e for e in entries if e["type"]=="release" and re.fullmatch(r"1\.1[3-7](?:\.\d+)?",e["id"])),
                   key=lambda e:tuple(map(int,e["id"].split("."))))
    rows=list(samples()); raw_input="".join(" ".join(map(str,r))+"\n" for r in rows)
    (args.output/"samples.txt").write_text(raw_input)
    lib=lib_init(args.lib.resolve()); results=[]
    with tempfile.TemporaryDirectory(dir=args.cache) as tmp:
        subprocess.run([args.javac,"-source","8","-target","8","-d",tmp,str(PACKAGE/"LateBiomeProbe.java")],check=True)
        with cf.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            jobs={pool.submit(run_one,e,args,rows,raw_input,Path(tmp),lib):e for e in targets}
            for job in cf.as_completed(jobs):
                e=jobs[job]
                try: result=job.result()
                except Exception as ex: result={"version":e["id"],"status":"error","samples":0,"detail":str(ex)}
                print(result["version"],result["status"],result.get("mismatches",result.get("detail","")),flush=True)
                results.append(result)
    data={"scope":"Fresh default Java Edition Overworld biome generator; normal preset, four seeds; quarter and block scale. Not terrain, dimensions, structures, presets, or saved-world upgrades.",
          "manifest":MANIFEST,"sample_format":"Signed decimal seed, scale, x, block_y, z (space-separated). scale 4 uses quart x/z; scale 1 uses block x/z. Same row order in expected/<expected_sha256>.txt.",
          "sample_set_sha256":hashlib.sha256(raw_input.encode()).hexdigest(),
          "versions":sorted(results,key=lambda r:tuple(map(int,r["version"].split("."))))}
    (args.output/"report.json").write_text(json.dumps(data,indent=2)+"\n")
    return int(any(r["status"]!="sampled-match" for r in results))

if __name__=="__main__":
    raise SystemExit(main())
