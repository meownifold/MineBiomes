#!/usr/bin/env python3
"""Re-run the Mojang Java 26.1..26.4 release Overworld sample, using official server JARs."""
import argparse
import ctypes as C
import gzip
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import urllib.request
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = 'https://piston-meta.mojang.com/mc/game/version_manifest_v2.json'

def fetch(url, dest, digest=None, size=None):
    def valid(p):
        return (p.is_file() and (size is None or p.stat().st_size == size)
                and digest and hashlib.sha1(p.read_bytes()).hexdigest() == digest)
    if valid(dest):
        return
    tmp = dest.with_suffix('.download')
    with urllib.request.urlopen(url, timeout=120) as r, tmp.open('wb') as f:
        while block := r.read(1 << 20):
            f.write(block)
    if digest and not valid(tmp):
        raise ValueError('SHA1/size failed: ' + str(dest))
    tmp.replace(dest)

def entries(manifest):
    selected = []
    for v in manifest['versions']:
        if v['type'] != 'release' or not re.fullmatch(r'26\.\d+(?:\.\d+)?', v['id']):
            continue
        version = tuple(map(int, v['id'].split('.')))
        if (26, 1) <= version <= (26, 4):
            selected.append((version, v))
    return [v for _,v in sorted(selected)]

def get_points(java, work, jar, vid):
    extract = work / 'unpacked'
    extract.mkdir(exist_ok=True)
    with ZipFile(jar) as z:
        jars = [z.extract(n, extract) for n in z.namelist()
                if n.endswith('.jar') and n.startswith(('META-INF/libraries/', 'META-INF/versions/'))]
    probe = ROOT / 'tools' / 'VanillaOverworld.java'
    alt = ROOT / 'tools' / 'compat' / 'modern_26' / 'VanillaEarly26.java'
    if vid not in ('26.3','26.4'):
        probe = alt
    p = subprocess.run([java, '-Xmx800m', '-XX:ActiveProcessorCount=2', '-cp', os.pathsep.join(jars),
                        str(probe), 'points'], cwd=work, capture_output=True, text=True)
    if p.returncode:
        raise RuntimeError((p.stderr or p.stdout)[-8000:])
    lines = [s.removeprefix('MB_POINT ').split() for s in p.stdout.splitlines() if s.startswith('MB_POINT ')]
    if len(lines)!=3587 or len({tuple(row[:4]) for row in lines})!=3587:
        raise ValueError(f'expected 3,587 unique positions; got {len(lines)}')
    return ''.join('\t'.join(row)+'\n' for row in lines).encode()

def audit(lib, vid, rows):
    lib.mb_release_id.argtypes = [C.c_char_p]
    lib.cv_biome_name.argtypes = [C.c_int, C.c_int]
    lib.cv_biome_name.restype = C.c_char_p
    lib.cv_biome_at.argtypes=[C.c_int,C.c_uint64,*([C.c_int]*5)]
    lib.cv_biomes.argtypes=[C.c_int,C.c_uint64,*([C.c_int]*8),C.POINTER(C.c_int),C.c_int]
    mc=lib.mb_release_id(vid.encode())
    if mc<=0:
        raise ValueError('unregistered release: '+vid)
    def name(num):
        n=lib.cv_biome_name(mc,num)
        return None if n is None else 'minecraft:'+n.decode()
    # Compare field-by-field; keep exact mismatch count even if a backend is wrong.
    pts = [(*map(int, r[:4]),r[4]) for r in [s.split() for s in rows.decode().splitlines()]]
    single,batch,examples=0,0,[]
    cover={}
    for seed,x,y,z,expected in pts:
        if seed==8675309 and y==0 and 1456<=x<1488 and 336<=z<368:
            cover[x,z]=expected
        actual=name(lib.cv_biome_at(mc,seed,0,0,x,y,z))
        if actual!=expected:
            single+=1
            if len(examples)<5: examples.append([seed,x,y,z,expected,actual])
    grid=(C.c_int*1024)()
    rc=lib.cv_biomes(mc,8675309,0,0,1,1456,336,0,32,32,grid,len(grid))
    if rc!=0: raise ValueError('batch error: '+str(rc))
    for i,v in enumerate(grid):
        batch+=name(v)!=cover[1456+i%32,336+i//32]
    return dict(native_lookup=vid,native_lookup_api="mb_release_id",samples=len(pts),mismatches=single,batch_samples=len(grid),
                batch_mismatches=batch,seeds=len({p[0] for p in pts}),distinct_biomes=len({p[4] for p in pts}),
                first_mismatches=examples,status='sample-mismatch' if single or batch else 'sample-match')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--manifest',type=Path,help='cached official version_manifest_v2.json')
    parser.add_argument('--cache',type=Path,required=True,help='local non-distributed JAR/scratch cache')
    parser.add_argument('--out',type=Path,required=True)
    parser.add_argument('--java',default='java',help='Java 25 executable')
    parser.add_argument('--lib',type=Path,required=True)
    parser.add_argument('--release',action='append',help='just this release (repeatable)')
    args=parser.parse_args()
    java=str(Path(args.java).resolve()) if os.sep in args.java else args.java
    cache=args.cache.resolve();cache.mkdir(exist_ok=True,parents=True)
    args.out.mkdir(parents=True,exist_ok=True)
    m=args.manifest or cache/'manifest.json'
    if not args.manifest: fetch(MANIFEST,m)
    official=entries(json.loads(m.read_bytes()))
    lib=C.CDLL(str(args.lib.resolve()))
    if args.release:
        unknown = set(args.release) - {e['id'] for e in official}
        if unknown: parser.error("not in official 26.1..26.4 releases: " + ', '.join(sorted(unknown)))
    failed = []
    for e in official:
        vid=e['id']
        if args.release and vid not in args.release: continue
        work=cache/vid
        work.mkdir(exist_ok=True)
        print('Verifying',vid,flush=True)
        fetch(e['url'],work/'version.json',e['sha1'])
        data=json.loads((work/'version.json').read_bytes())
        server=data['downloads']['server']
        fetch(server['url'],work/'server.jar',server['sha1'],server['size'])
        rows=get_points(java,work,work/'server.jar',vid)
        identity=hashlib.sha256(rows).hexdigest()
        fixture=f'points-{identity}.tsv.gz'
        (args.out/fixture).write_bytes(gzip.compress(rows,compresslevel=9,mtime=0))
        rec=dict(id=vid,descriptor_url=e['url'],descriptor_sha1=e['sha1'],server_url=server['url'],
                 server_sha1=server['sha1'],server_bytes=server['size'],oracle_fixture=fixture,
                 oracle_tsv_sha256=identity,**audit(lib,vid,rows))
        (args.out/(vid+'.json')).write_text(json.dumps(rec,indent=2)+'\n')
        print(vid,rec['samples'],rec['mismatches'],rec['batch_mismatches'],flush=True)
        if rec['status'] != 'sample-match': failed.append(vid)
    if failed: raise SystemExit('Mismatch: ' + ', '.join(failed))
if __name__=='__main__':
    main()
