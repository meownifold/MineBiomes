#!/usr/bin/env python3
"""Verify and sample official Java 1.18-1.21.* vanilla bundles. No server/network listeners."""
import argparse, concurrent.futures, ctypes, gzip, hashlib, json, os, re, subprocess, sys, tempfile, urllib.request, zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
MANIFEST='https://piston-meta.mojang.com/mc/game/version_manifest_v2.json'
def get(url,path,sha=None):
    path.parent.mkdir(parents=True,exist_ok=True)
    if path.exists() and sha and hashlib.sha1(path.read_bytes()).hexdigest()==sha: return path
    import time
    for i in range(4):
        try:
            with urllib.request.urlopen(url,timeout=90) as r: b=r.read()
            if sha and hashlib.sha1(b).hexdigest()!=sha: raise IOError("SHA mismatch: "+url)
            path.write_bytes(b); return path
        except Exception:
            if i==3: raise
            time.sleep(i+1)
def fetch(args):
    cache=args.cache
    mf=json.loads(get(MANIFEST,cache/'manifest.json').read_bytes())
    versions=[v for v in reversed(mf['versions']) if v['type']=='release' and re.fullmatch(r'1\.(?:18|19|20|21)(?:\.\d+)?',v['id'])]
    if args.only: versions=[v for v in versions if v['id'] in args.only]
    def one(v):
        folder=cache/v['id']; m=json.loads(get(v['url'],folder/'meta.json',v['sha1']).read_bytes())
        for n in ('server','server_mappings'):
            d=m['downloads'][n]; get(d['url'],folder/n,d['sha1'])
        print(v['id'],m['downloads']['server']['sha1'],flush=True)
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as ex: list(ex.map(one,versions))
    return [v['id'] for v in versions]

CLASSES=set("SharedConstants Bootstrap RegistryAccess WorldGenSettings WorldPresets VanillaRegistries HolderGetter HolderLookup$Provider WorldPreset Holder ResourceKey Registries LevelStem WorldDimensions NoiseBasedChunkGenerator NoiseGeneratorSettings RandomState ChunkGenerator MultiNoiseBiomeSource Climate$Sampler Climate$ParameterList Climate$RTree BiomeManager BiomeManager$NoiseBiomeSource BlockPos Registry".split())
def mapping(f,out):
    simple=lambda n:n.rsplit(".",1)[-1] if n.startswith("net.minecraft.") else n
    c=None;rows={}
    for ln in f.read_text().splitlines():
        if not ln or ln.startswith("#"):continue
        if not ln.startswith(" "):
            n,ob=ln.removesuffix(":").split(" -> "); c=simple(n)
            if c in CLASSES:rows["C."+c]=ob
            continue
        if c not in CLASSES:continue
        left,ob=ln.strip().split(" -> "); left=re.sub(r"^\d+:\d+:","",left)
        if "(" in left:
            m=re.match(r"[^ ]+ ([^(]+)\(([^)]*)\)",left)
            if m:rows["M."+c+"."+m[1]+"("+",".join(simple(k) for k in m[2].split(","))+")"]=ob
        else:
            rows["F."+c+"."+left.split()[1]]=ob
    out.write_text("".join(f"{k}\t{x}\n" for k,x in rows.items()))
def verify(cache,v):
    folder=cache/v
    mf=json.loads((cache/'manifest.json').read_text())
    desc=next(x for x in mf['versions'] if x['id']==v and x['type']=='release')
    meta_bytes=(folder/'meta.json').read_bytes()
    if hashlib.sha1(meta_bytes).hexdigest()!=desc['sha1']:
        raise ValueError('Mismatch: '+v+' metadata')
    meta=json.loads(meta_bytes)
    for name in ('server','server_mappings'):
        if hashlib.sha1((folder/name).read_bytes()).hexdigest()!=meta['downloads'][name]['sha1']:
            raise ValueError('Mismatch '+v+' '+name)
    return desc,meta

def prepare(folder,cache):
    verify(cache,folder.name)
    mapping(folder/'server_mappings',folder/'oracle-map.tsv')
    cp=[]
    with zipfile.ZipFile(folder/'server') as z:
        for group in ('versions','libraries'):
            for line in z.read('META-INF/'+group+'.list').decode().splitlines():
                if not line.strip():continue
                sha,_,name=line.split('\t');dest=cache/'jars'/(sha+'.jar')
                dest.parent.mkdir(parents=True,exist_ok=True)
                if not dest.exists() or hashlib.sha256(dest.read_bytes()).hexdigest()!=sha:
                    b=z.read('META-INF/'+group+'/'+name)
                    if hashlib.sha256(b).hexdigest()!=sha: raise ValueError('Bundled JAR mismatch: '+name)
                    with tempfile.NamedTemporaryFile(dir=dest.parent,delete=False) as tmp:tmp.write(b)
                    os.replace(tmp.name,dest)
                cp.append(str(dest.resolve()))
    return cp
def point_list():
    import random
    rng=random.Random(52401);p=[]
    for seed in (0,1,-1,42,293,514,8675309,-3829811542736183482):
        for x,y,z in [(0,64,0),(1,63,-1),(-5,-48,7),(1472,0,352)]+[(rng.randrange(-29990000,29990000),rng.randrange(-64,320),rng.randrange(-29990000,29990000)) for _ in range(128)]:
            p.append(f"{seed} {x} {y} {z}")
    return p
def execute(args,v):
    cache=args.cache.resolve(); folder=cache/v;classes=cache/'harness'
    cp=prepare(folder,cache);pts=folder/'points.txt';pts.write_text("\n".join(point_list())+"\n")
    cmd=[args.java,'-Xms64m','-Xmx550m','-XX:ActiveProcessorCount=2','-cp',os.pathsep.join([str(classes)]+cp),'minebiomes.oracle.ModernOracle',str(folder/'oracle-map.tsv'),str(pts)]
    with (folder/'run.log').open('w') as log:
        result=subprocess.run(cmd,cwd=folder,stdout=log,stderr=subprocess.STDOUT,timeout=160)
    print(v,'JVM',result.returncode,flush=True)
    return result.returncode
def report(args,v):
    folder=args.cache/v
    desc,meta=verify(args.cache,v)
    gold=re.findall(r'MB_POINT (-?\d+ -?\d+ -?\d+ -?\d+) minecraft:([a-z_0-9]+)',(folder/'run.log').read_text())
    if [a for a,b in gold]!=point_list():raise ValueError(f'{v}: incomplete or stale run ({len(gold)} points)')
    out=args.out;out.mkdir(parents=True,exist_ok=True);goldbytes=''.join(f'{a} {b}\n' for a,b in gold).encode()
    sig=hashlib.sha256(goldbytes).hexdigest()
    (out/(sig+'.txt.gz')).write_bytes(gzip.compress(goldbytes,mtime=0))
    errs=compare(args.native,v,gold)
    d={'release':v,'native_lookup':v,'server_sha1':meta['downloads']['server']['sha1'],'metadata_sha1':desc['sha1'],'mappings_sha1':meta['downloads']['server_mappings']['sha1'],'official_blocks':len(gold),'different_biomes':len({b for _,b in gold}),'mismatches':len(errs),'status':'sample-match' if not errs else 'sample-mismatch','expected_sha256':sig,'differences':errs}
    (out/(v+'.json')).write_text(json.dumps(d,indent=2)+'\n');print(v,'matches',len(gold)-len(errs),'/',len(gold), '; first differences:',errs[:2],flush=True)
    return bool(errs)

def compare(native,v,gold):
    lib=ctypes.CDLL(str(native.resolve()))
    lib.mb_release_id.argtypes=[ctypes.c_char_p]
    lib.cv_biome_at.argtypes=[ctypes.c_int,ctypes.c_uint64]+[ctypes.c_int]*5
    lib.cv_biome_name.argtypes=[ctypes.c_int,ctypes.c_int]; lib.cv_biome_name.restype=ctypes.c_char_p
    rid=lib.mb_release_id(v.encode())
    if not rid: raise ValueError('release unavailable in native library: '+v)
    errs=[]
    for argsline,expected in gold:
        seed,x,y,z=map(int,argsline.split())
        bid=lib.cv_biome_at(rid,seed,0,0,x,y,z); name=lib.cv_biome_name(rid,bid)
        actual=name.decode() if name else f'<unknown:{bid}>'
        if actual!=expected: errs.append([seed,x,y,z,expected,actual])
    return errs

def replay(args,v):
    rec=json.loads((args.out/(v+'.json')).read_text())
    sig=rec['expected_sha256']
    data=gzip.decompress((args.out/(sig+'.txt.gz')).read_bytes())
    if hashlib.sha256(data).hexdigest()!=sig: raise ValueError('Fixture corrupt: '+v)
    gold=[line.rsplit(' ',1) for line in data.decode().splitlines()]
    if [a for a,b in gold]!=point_list():raise ValueError('Fixture coordinates differ: '+v)
    errors=compare(args.native,v,gold)
    print(f'{v}: {len(gold)-len(errors)}/{len(gold)}',errors[:3])
    return bool(errors)

# One or two coordinates selected to discriminate each of the five adjacent 1.18+
# climate lookup tables in the pinned dependency. Selection is not the oracle:
# expected answers come from each independent Minecraft release.
BOUNDARY_POINTS=[
    "42 -131310 -23 20059", "42 -155957 -59 -186250", "42 492210 28 -235714",
    "42 -300819 23 -353919", "42 -394660 -41 158925", "42 351601 99 120370"]
BOUNDARY_VERSIONS=["1.18.2","1.19","1.19.2","1.19.3","1.19.4","1.20","1.21.3","1.21.4","1.21.5"]
def run_boundaries(args):
    def sample(v):
        folder=args.cache/v;cp=prepare(folder,args.cache)
        pts=folder/'boundary-points.txt';pts.write_text('\n'.join(BOUNDARY_POINTS)+'\n')
        cmd=[args.java,'-Xms64m','-Xmx550m','-XX:ActiveProcessorCount=2','-cp',
             os.pathsep.join([str(args.cache/'harness')]+cp),'minebiomes.oracle.ModernOracle',str(folder/'oracle-map.tsv'),str(pts)]
        result=subprocess.run(cmd,cwd=folder,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=160,text=True)
        (folder/'boundaries.log').write_text(result.stdout)
        if result.returncode:raise RuntimeError(v+' boundary oracle failed')
        rows=re.findall(r'MB_POINT (-?\d+ -?\d+ -?\d+ -?\d+) minecraft:([a-z_0-9]+)',result.stdout)
        if [a for a,b in rows]!=BOUNDARY_POINTS:raise ValueError(v+' missing target points')
        diffs=compare(args.native,v,rows)
        print(v,'boundary-fixture differences:',diffs,flush=True)
        return {'release':v,'server_sha1':json.loads((folder/'meta.json').read_text())['downloads']['server']['sha1'],
                'biomes':[biome for _,biome in rows],'differences':diffs}
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as ex:
        rows=list(ex.map(sample,BOUNDARY_VERSIONS))
    args.out.mkdir(exist_ok=True,parents=True)
    (args.out/'boundary-witnesses.json').write_text(json.dumps({'points':BOUNDARY_POINTS,'versions':rows},indent=2)+'\n')
    return any(x['differences'] for x in rows)

def main():
    p=argparse.ArgumentParser(); p.add_argument('--cache',type=Path);p.add_argument('--only',nargs='+');p.add_argument('--jobs',type=int,default=3);p.add_argument('--mode',choices=['fetch','run','report','replay','boundaries','all'],default='all');p.add_argument('--java',default='java');p.add_argument('--javac',default='javac')
    p.add_argument('--native',type=Path,default=ROOT/'build-compat/libCubiomesProfile.so');p.add_argument('--out',type=Path,default=ROOT/'compat-evidence/modern_18_21')
    args=p.parse_args()
    if args.mode=='replay':
        vs=args.only or [f.stem for f in sorted(args.out.glob('1.*.json'))]
        if not vs: p.error('no saved release fixtures found')
        sys.exit(int(any([replay(args,v) for v in vs])))
    if args.cache is None:p.error('--cache is required for Mojang JAR operations')
    args.cache=args.cache.resolve()
    if args.mode in ('fetch','all'): vs=fetch(args)
    else: vs=args.only or sorted(d.name for d in args.cache.iterdir() if d.is_dir() and re.fullmatch(r'1\.\d+(?:\.\d+)?',d.name))
    if args.mode in ('all','run','boundaries'):
        classes=args.cache/'harness'; classes.mkdir(parents=True,exist_ok=True)
        subprocess.run([args.javac,'--release','17','-d',str(classes),str(ROOT/'tools/compat/modern_18_21/ModernOracle.java')],check=True)
        if args.mode=='boundaries':sys.exit(int(run_boundaries(args)))
        with concurrent.futures.ThreadPoolExecutor(args.jobs) as ex:
            if any(list(ex.map(lambda v:execute(args,v),vs))): sys.exit(1)
    if args.mode in ('all','report'):
        if any([report(args,v) for v in vs]):sys.exit(2)
if __name__=='__main__':main()
