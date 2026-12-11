"""Verify with MineBiomes' SHA-pinned Mojang JAR fixture outputs."""
import argparse, ctypes as C, gzip, hashlib, json
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("adapter",type=Path,help="fixture library linked against Cubiomes")
p.add_argument("evidence",type=Path)
a=p.parse_args()
lib=C.CDLL(str(a.adapter.resolve()))
lib.version.argtypes=[C.c_char_p]
lib.name.argtypes=[C.c_int,C.c_int]; lib.name.restype=C.c_char_p
lib.sample.argtypes=[C.c_int,C.c_uint64]+[C.c_int]*7+[C.POINTER(C.c_int)]
def output(v,seed,x,y,z,w,h,scale=1):
 arr=(C.c_int*(w*h))()
 assert lib.sample(v,seed,scale,x,y,z,w,h,0,arr)==0
 return arr
legacy=a.evidence/'legacy-plane'
report=json.loads((legacy/'report.json').read_text())
bad=0
for r in report['versions']:
 name=r['release']; v=lib.version(name.encode())
 if not v: continue
 data=gzip.decompress((legacy/(r['oracle_sha256']+'.bin.gz')).read_bytes())
 assert hashlib.sha256(data).hexdigest()==r['oracle_sha256']
 cur=0; diff=[]
 for seed,x,y,z,w,h in report['tiles']:
  arr=output(v,seed,x,y,z,w,h)
  diff.extend((seed,x+i%w,y,z+i//w,d-0,n) for i,(d,n) in enumerate(zip(data[cur:cur+w*h],arr,strict=True)) if n!=d)
  cur+=w*h
 assert cur==len(data)
 bad+=len(diff)
 print(name,cur,len(diff),diff[:2])
modern=a.evidence/'modern_18_21'
for p in sorted(modern.glob("1.*.json")):
 name=p.stem; v=lib.version(name.encode())
 if not v:continue
 r=json.loads(p.read_text())
 data=gzip.decompress((modern/(r['expected_sha256']+'.txt.gz')).read_bytes())
 assert hashlib.sha256(data).hexdigest()==r['expected_sha256']
 diff=[]
 for line in data.decode().splitlines():
  s,x,y,z,n=line.split()
  biome=output(v,int(s),int(x),int(y),int(z),1,1)[0]
  label=lib.name(v,biome)
  if label is None or label.decode()!=n:diff.append((s,x,y,z,n,label))
 bad+=len(diff)
 print(name,len(data.decode().splitlines()),len(diff),diff[:2])
v=lib.version(b"1.21.3")
got=output(v,3298291898816394386,16422,54,40553,1,1)[0]
print("1.21.3 official depth boundary witness",got)
bad+=got!=4
raise SystemExit(bool(bad))
