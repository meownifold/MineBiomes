#!/usr/bin/env python3
"""Replay or sample official 1.15–1.17.1 Legacy Overworld block planes."""
import argparse
import concurrent.futures
import ctypes as C
import gzip
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
from vanilla_legacy_late import MANIFEST, PACKAGE, arguments, lib_init, read_url, verified

# seed, x, y (constant-column probe ignores Y), z, width, height.
TILES = [
    # Integer-distance tie: 1.17.1 JAR returns 45, previous MineBiomes returns 0.
    (-2492997386863441599, -98917, 0, 131426, 5, 5),
    (8675309, -1027, 0, -1537, 71, 65),
    (8675309, -465, 68, -769, 33, 29),
    (8675309, -152, 127, -256, 25, 23),
    (8675309, 97, 255, -11, 33, 35),
    (8675309, 461, -38, 509, 23, 25),
    (8675309, 921, 255, 1019, 24, 20),
    (0, -95015, 64, 627, 30, 29),
    (-1, -3903, 92, 1457, 13, 17),
    (-7046029254386353131, -7, 0, -16, 43, 39),
    (293, 29999983, 127, -30000000, 18, 17),
    (514, -30000000, 0, 29999984, 1, 17),
    (-1, -17, 255, -8, 19, 1),
]
def check(lib, version, tiles, ids):
    rid = lib.mb_release_id(version.encode())
    assert rid > 0, version
    diff = []
    start = 0
    for seed,x,y,z,w,h in tiles:
        got=(C.c_int*(w*h))()
        if lib.cv_biomes(rid,seed,0,0,1,x,z,y,w,h,got,w*h):
            raise RuntimeError(f"{version}: native rejected {seed} ({x},{y},{z}) {w}x{h}")
        for j,expected in enumerate(ids[start:start+w*h]):
            if got[j]!=expected:
                diff.append([seed,x+j%w,y,z+j//w,expected,got[j]])
        start += w*h
    assert start==len(ids)
    return diff

def case(desc,a,harness,lib,tiles,text):
    v=desc["id"]
    folder=a.cache/v
    folder.mkdir(parents=True,exist_ok=True)
    meta=json.loads(verified(folder/"meta.json",desc["url"],desc["sha1"]))
    ds=meta["downloads"]
    for role,name in (("server","server.jar"),("server_mappings","mappings.txt")):
        d=ds[role]; verified(folder/name,d["url"],d["sha1"])
    java=a.java17 if v.startswith("1.17") else a.java8
    cmd=[java,"-Xmx384m","-XX:ActiveProcessorCount=1","-Dlog4j2.formatMsgNoLookups=true",
         "-cp",os.pathsep.join(map(str,[harness,folder/"server.jar"])),"LateBiomeProbe",
         *arguments(v,(folder/"mappings.txt").read_text())]
    proc=subprocess.run(cmd,cwd=folder,input=text,text=True,capture_output=True,timeout=160,check=True)
    ids=[int(i) for i in re.findall(r"^MB (\d+)$",proc.stdout,re.M)]
    n=sum(t[4]*t[5] for t in tiles)
    if len(ids)!=n: raise RuntimeError(f"{v}: {len(ids)}/{n} points")
    b=bytes(ids)
    sig=hashlib.sha256(b).hexdigest()
    (a.output/(sig+".bin.gz")).write_bytes(gzip.compress(b,mtime=0))
    errors=check(lib,v,tiles,ids)
    print(v,n,len(errors),errors[:2],flush=True)
    return {"release":v,"server_sha1":ds["server"]["sha1"],"mappings_sha1":ds["server_mappings"]["sha1"],
            "metadata_sha1":desc["sha1"],"points":n,"mismatches":len(errors),
            "examples":errors[:12],"oracle_sha256":sig}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--lib",type=Path,required=True)
    p.add_argument("--output",type=Path,required=True)
    p.add_argument("--cache",type=Path)
    p.add_argument("--manifest",type=Path)
    p.add_argument("--java8",default="java")
    p.add_argument("--java17",default="java")
    p.add_argument("--javac",default="javac")
    p.add_argument("--jobs",type=int,default=2)
    p.add_argument("--replay",action="store_true")
    p.add_argument("--extra-tiles",type=Path,help="JSON array of extra [seed,x,y,z,w,h] inputs")
    args=p.parse_args()
    for field in ("java8","java17","javac"):
        path=getattr(args,field)
        if os.sep in path: setattr(args,field,str(Path(path).resolve()))
    lib=lib_init(args.lib.resolve())
    if args.replay:
        m=json.loads((args.output/"report.json").read_text()); n=0
        for r in m["versions"]:
            b=gzip.decompress((args.output/(r["oracle_sha256"]+".bin.gz")).read_bytes())
            assert hashlib.sha256(b).hexdigest()==r["oracle_sha256"]
            d=check(lib,r["release"],m["tiles"],b)
            print(r["release"],len(b),len(d),d[:2])
            n+=len(d)
        return bool(n)
    if args.cache is None: p.error("provide --cache for a fresh JAR test")
    args.cache=args.cache.resolve(); args.cache.mkdir(parents=True,exist_ok=True)
    args.output=args.output.resolve(); args.output.mkdir(parents=True,exist_ok=True)
    tiles=TILES+(json.loads(args.extra_tiles.read_text()) if args.extra_tiles else [])
    rows="".join(f"{seed} 1 {x+dx} {y} {z+dz}\n"
              for seed,x,y,z,w,h in tiles for dz in range(h) for dx in range(w))
    manifest=(args.manifest.read_bytes() if args.manifest else read_url(MANIFEST))
    targets=sorted((d for d in json.loads(manifest)["versions"]
                    if d["type"]=="release" and re.fullmatch(r"1\.(15|16|17)(\.\d+)?",d["id"])),
                   key=lambda d:tuple(map(int,d["id"].split("."))))
    assert len(targets)==11, "wrong archive coverage"
    with tempfile.TemporaryDirectory(dir=args.cache) as h:
        subprocess.run([args.javac,"-source","8","-target","8","-d",h,str(PACKAGE/"LateBiomeProbe.java")],check=True)
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as ex:
            result=list(ex.map(lambda d:case(d,args,h,lib,tiles,rows),targets))
    (args.output/"report.json").write_text(json.dumps({"tiles":tiles,"versions":result},indent=2)+"\n")
    return any(r["mismatches"] for r in result)
if __name__=="__main__":
    raise SystemExit(main())
