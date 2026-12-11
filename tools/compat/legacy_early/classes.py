"""Small JVM classfile reader; used only to locate signatures in official legacy servers."""
import struct
from collections import namedtuple
Method = namedtuple('Method','access name desc code')

class Class:
    def __init__(self,b):
        self.p=8
        def get(n):
            start=self.p; self.p+=n
            return b[start:self.p]
        def ui(n): return int.from_bytes(get(n),'big')
        def attrs():
            out={}
            for _ in range(ui(2)):
                name=pool[ui(2)][1]; out[name]=get(ui(4))
            return out
        pool=[None]; size=ui(2)
        while len(pool)<size:
            tag=ui(1)
            if tag==1: v=(get(ui(2)).decode('utf-8','replace'),)
            elif tag in (3,4): v=(get(4),)
            elif tag in (5,6): pool.append((tag,get(8))); pool.append(None); continue
            elif tag in (7,8,16,19,20): v=(ui(2),)
            elif tag in (9,10,11,12,17,18): v=(ui(2),ui(2))
            elif tag==15: v=(ui(1),ui(2))
            else: raise ValueError(tag)
            pool.append((tag,*v))
        self.pool=pool; self.access=ui(2); self.name=pool[pool[ui(2)][1]][1]; self.super_index=ui(2); get(2*ui(2))
        for _ in range(ui(2)): get(6); attrs()
        self.methods=[]
        for _ in range(ui(2)):
            a,n,d=ui(2),pool[ui(2)][1],pool[ui(2)][1]
            code=attrs().get('Code',b''); self.methods.append(Method(a,n,d,code[8:8+int.from_bytes(code[4:8],'big')]))
    def refs(self,tag):
        p=self.pool
        for i,r in enumerate(p):
            if not r or r[0]!=tag: continue
            yield i,p[p[r[1]][1]][1],p[p[r[2]][1]][1],p[p[r[2]][2]][1]

def discover(jar):
    """Resolve names without evaluating any obfuscated code or depending on community mappings."""
    import zipfile
    with zipfile.ZipFile(jar) as z:
        layer=None; factory=None; blocks=None; cache=None
        for n in z.namelist():
            if '/' in n or not n.endswith('.class') or '$' in n: continue
            b=z.read(n)
            if b'(IIII)[I' in b and ('[L'+n[:-6]+';').encode() in b:
                c=Class(b)
                fs=[m for m in c.methods if m.access&8 and m.desc.startswith('(JL') and m.desc.endswith(')[L'+c.name+';')]
                getters=[m for m in c.methods if m.access&0x400 and m.desc=='(IIII)[I']
                if fs and getters:
                    assert layer is None; layer=c.name; factory=min(fs,key=lambda m:len(m.desc)); getter=getters[0].name
            if b'before Bootstrap' in b and b'Blocks' in b: blocks=Class(b)
            if b'(I)[I' in b and b'cache:' in b:
                c=Class(b); rs=[m for m in c.methods if m.access&1 and m.access&8 and m.desc=='()V']
                if len(rs)==1: cache=(c.name,rs[0].name)
        assert layer and factory,(layer,factory)
        boot=('-', '-')
        if blocks:
            for _,cl,n,d in blocks.refs(10):
                if d!='()Z' or cl+'.class' not in z.namelist(): continue
                c=Class(z.read(cl+'.class'))
                checks=[m for m in c.methods if m.name==n and m.desc=='()Z' and m.access&8]
                for m in checks:
                    if len(m.code)!=4 or m.code[0]!=0xb2 or m.code[3]!=0xac: continue
                    flag=m.code[1:3]
                    setters=[s for s in c.methods if s.access&8 and s.desc=='()V' and b'\x04\xb3'+flag in s.code]
                    if len(setters)==1: boot=(c.name,setters[0].name)
        return [layer,factory.name,getter,*boot,*(cache or ('-','-'))]
