#!/usr/bin/env python3
"""Compare 1.7–1.12 default Overworld biome IDs to SHA-1-verified vanilla Java server JARs.

Example (JDK 8, no EULA acceptance, running server, server files or sign-in needed):
  python3 tools/vanilla_legacy_early.py --jdk /opt/jdk8 --library build/libCubiomesProfile.so \
      --cache /tmp/minebiomes-early --out compat-evidence/legacy_early --jobs 2
Omit --versions for all 33 stable releases in these launcher families. Each vanilla oracle is
started in a private temporary working directory and generates tiles through the game's real
GenLayer factory. No vanilla/copyrighted classfiles are bundled with this test suite.
"""
import argparse
import concurrent.futures
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from urllib.request import urlopen
from urllib.parse import urlparse

AUX=Path(__file__).resolve().parent/'compat'/'legacy_early'
sys.path.insert(0,str(AUX))
from classes import discover

MANIFEST='https://piston-meta.mojang.com/mc/game/version_manifest_v2.json'
SEEDS=(0,1,-1,42,8675309,-1155484576,9223372036854775807,-9223372036854775808)
# Fixed, unaligned tiles deliberately bridge positive/negative chunk boundaries and the origin.
# Then add 48 sparse, deterministic positions near origin, in the intermediate world, and
# across most of the world border. The recurrence is explicitly portable.
def tiles():
    start=[(-7,-7),(-3,-3),(0,0),(15,-17),(-33,31),(127,125),
           (-513,1021),(12345,-54321),(-29999999,29999988),(29999988,-29999999)]
    rng=0x20261209
    for i in range(48):
        radius=(2048,65536,29000000)[i%3]
        xy=[]
        for _ in range(2):
            rng=(1664525*rng+1013904223)&0xffffffff
            xy.append(rng%(2*radius+1)-radius)
        start.append(tuple(xy))
    return [(seed,x,z,8,8) for seed in SEEDS for x,z in start]

def sha1(b): return hashlib.sha1(b).hexdigest()
def fetch(url):
    u=urlparse(url)
    if u.scheme!='https' or not ((u.hostname or '').endswith('.mojang.com') or (u.hostname or '').endswith('.minecraft.net')):
        raise ValueError('Not an HTTPS Mojang URL: '+url)
    with urlopen(url,timeout=150) as f: return f.read()

def checked(cache,url,sha):
    if cache.exists():
        if sha1(cache.read_bytes())==sha: return cache
        raise ValueError('Cached bytes do not match Mojang SHA-1: '+cache.name)
    data=fetch(url)
    if sha1(data)!=sha: raise ValueError('Download checksum mismatch: '+url)
    tmp=cache.with_suffix(cache.suffix+'.tmp'); tmp.write_bytes(data); os.replace(tmp,cache); return cache

def native(lib,ver,rowset,allow_family):
    lib=C.CDLL(str(lib))
    lib.cv_version_id.argtypes=[C.c_char_p]; lib.cv_version_id.restype=C.c_int
    lookup=getattr(lib,'mb_release_id',lib.cv_version_id)
    lookup.argtypes=[C.c_char_p]; lookup.restype=C.c_int
    mc=lookup(ver.encode()); using=ver; resolver=lookup.__name__
    if mc<=0 and allow_family:
        using='.'.join(ver.split('.')[:2]); mc=lib.cv_version_id(using.encode()); resolver='cv_version_id'
    if mc<=0: raise ValueError('Native library does not recognize exact release '+ver+'; rebuild it or pass --allow-family')
    lib.cv_biomes.argtypes=[C.c_int,C.c_uint64,*[C.c_int]*8,C.POINTER(C.c_int),C.c_int]; lib.cv_biomes.restype=C.c_int
    result=[]
    for seed,x,z,w,h in rowset:
        cells=(C.c_int*(w*h))()
        rc=lib.cv_biomes(mc,seed,0,0,1,x,z,64,w,h,cells,w*h)
        if rc!=0: raise ValueError('cv_biomes returned '+str(rc))
        result.extend(cells)
    return using,resolver,mc,result

def main():
    p=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--cache',required=True,type=Path,help='external Mojang JSON/JAR download cache')
    p.add_argument('--jdk',type=Path,required=True,help='JDK 8 home (java + javac)')
    p.add_argument('--library',type=Path,required=True,help='MineBiomes shared library')
    p.add_argument('--out',type=Path,required=True,help='output directory for JSON evidence')
    p.add_argument('--jobs',type=int,default=1); p.add_argument('--versions',nargs='+')
    p.add_argument('--allow-family',action='store_true',help='fall back to major/minor native recipe; recorded in evidence')
    args=p.parse_args()
    args.cache=args.cache.resolve(); args.cache.mkdir(parents=True,exist_ok=True)
    args.out=args.out.resolve(); args.out.mkdir(parents=True,exist_ok=True)
    lib=args.library.resolve(); jdk=args.jdk.resolve()
    versions=json.loads(fetch(MANIFEST))['versions']
    versions=[v for v in versions if v['type']=='release' and re.fullmatch(r'1\.(7|8|9|10|11|12)(\.\d+)?',v['id'])]
    if args.versions:
        missing=set(args.versions)-{v['id'] for v in versions}
        if missing: p.error('Not in scope or not an official release: '+', '.join(sorted(missing)))
        versions=[v for v in versions if v['id'] in args.versions]
    rowset=tiles()
    rows=''.join('%d\t%d\t%d\t%d\t%d\n'%r for r in rowset)
    suite={'description':'Default normal Overworld, scale 1 final block Voronoi biome ID; Y=64 in native (vanilla 2D ignores Y). Each tile traversed z outer, x inner. All integer coordinates are blocks.',
           'seeds':list(map(str,SEEDS)), 'tile_dimensions':[8,8],
           'tile_northwest_xz':[[x,z] for _,x,z,_,_ in rowset[:len(rowset)//len(SEEDS)]],
           'tile_input_sha256':hashlib.sha256(rows.encode('ascii')).hexdigest()}
    (args.out/'sample-set.json').write_text(json.dumps(suite,indent=2)+'\n')
    expected=len(rowset)*64; assert expected==29696
    def digest(ls): return hashlib.sha256(''.join(str(a)+'\n' for a in ls).encode('ascii')).hexdigest()
    with tempfile.TemporaryDirectory(prefix='minebiomes-early-') as td:
        temp=Path(td); inp=temp/'tiles.tsv'; inp.write_text(rows)
        subprocess.run([str(jdk/'bin/javac'),'-d',str(temp),str(AUX/'LegacyEarly.java')],check=True)
        def one(v):
            vid=v['id']; wd=temp/vid; wd.mkdir()
            evidence={'id':vid,'edition':'java','era':'legacy','oracle':'official server JAR, GenLayer final block-scale Voronoi output for default Overworld',
                      'manifestMetadataSha1':v['sha1'],'serverSha1':None,
                      'coordinates':'sample-set.json','testedCoordinateCount':0,'mismatchCount':None,'status':'untested'}
            try:
                metadata=checked(args.cache/(vid+'.json'),v['url'],v['sha1'])
                server=json.loads(metadata.read_bytes())['downloads']['server']
                jar=checked(args.cache/(vid+'.jar'),server['url'],server['sha1']); evidence['serverSha1']=server['sha1']
                a=discover(jar); evidence['symbols']={'genLayer':a[0],'factory':a[1],'sample':a[2],'bootstrap':a[3:5],'clearIntCache':a[5:7]}
                out=wd/'oracle.txt'
                cmd=[str(jdk/'bin/java'),'-Xmx256m','-Dlog4j2.formatMsgNoLookups=true','-cp',
                     str(temp)+os.pathsep+str(jar),'LegacyEarly',str(inp),str(out),*a]
                proc=subprocess.run(cmd,cwd=wd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=150)
                if proc.returncode: raise ValueError('Java oracle: '+proc.stdout[-1400:].strip())
                vanilla=[int(i) for i in out.read_text().splitlines()]; assert len(vanilla)==expected
                evidence['vanillaOutputSha256']=digest(vanilla)
                using,resolver,handle,c_data=native(lib,vid,rowset,args.allow_family)
                differences=[i for i,(c,j) in enumerate(zip(c_data,vanilla)) if c!=j]
                examples=[]
                for i in differences[:12]:
                    k,t=divmod(i,64); seed,x,z,w,h=rowset[k]
                    examples.append({'seed':str(seed),'x':x+t%w,'y':64,'z':z+t//w,
                                     'vanillaBiomeId':vanilla[i],'nativeBiomeId':c_data[i]})
                evidence.update(status='sampled-match' if not differences else 'mismatch',nativeLookup=using,
                                nativeResolver=resolver,nativeReleaseHandle=handle,
                                testedCoordinateCount=expected,mismatchCount=len(differences),examples=examples,
                                distinctVanillaBiomeIds=sorted(set(vanilla)),nativeOutputSha256=digest(c_data),
                                notes='Sample parity only, not an exhaustive proof. No structures, other dimensions, large biomes, or non-default generators tested.')
            except Exception as e:
                evidence['notes']=str(e)
            (args.out/(vid+'.json')).write_text(json.dumps(evidence,indent=2)+'\n')
            print(vid,evidence['status'],evidence['mismatchCount'], evidence['notes'] if evidence['status']=='untested' else '',flush=True)
            return evidence['status']
        status=list(concurrent.futures.ThreadPoolExecutor(max_workers=max(args.jobs,1)).map(one,versions))
        return int(any(s!='sampled-match' for s in status))
if __name__=='__main__': sys.exit(main())
