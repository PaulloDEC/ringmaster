import struct,glob,os
def objects(d):
    v,o,r=struct.unpack_from('<3I',d); n,=struct.unpack_from('<I',d,o); p=o+4; out=[]
    for _ in range(n):
        ln,=struct.unpack_from('<H',d,p); q=p+2; end=q+ln
        l,=struct.unpack_from('<H',d,q); cls=d[q+2:q+2+l].decode('latin1'); q+=2+l
        np,=struct.unpack_from('<I',d,q); q+=4; props={}
        for _ in range(np):
            l,=struct.unpack_from('<H',d,q); name=d[q+2:q+2+l].decode('latin1'); q+=2+l
            t,fl,dl=struct.unpack_from('<BIH',d,q); q+=7; raw=d[q:q+dl]; q+=dl
            if t==0: l,=struct.unpack_from('<H',raw); val=raw[2:2+l].split(b'\0')[0].decode('latin1')
            elif t in(1,2): val=struct.unpack_from('<3f',raw)
            elif t in(3,4,6): val=struct.unpack_from('<f',raw)[0]
            elif t==5: val=raw[0]
            elif t==7: val=struct.unpack_from('<4f',raw)
            else: val=raw
            props[name]=val
        assert q==end,(cls,q,end)
        p=end; out.append((cls,props))
    return out,p
def levels():
    R='/home/claude/levels/'
    fs=glob.glob(R+'psycho.rez/WORLDS/*/*.DAT')+glob.glob(R+'KPCPatch.rez/WORLDS/*/*.DAT')
    best={}
    for f in sorted(fs,key=lambda f:'KPCPatch' in f): best[os.path.basename(f)[:-4]]=f     # the patch's version wins
    return dict(sorted(best.items()))
import re
def bhdr(d,p):
    nxt,=struct.unpack_from('<I',d,p)
    if d[p+4:p+36]!=b'\0'*32: raise ValueError('hdr')
    q=p+36; fl,l=struct.unpack_from('<IH',d,q)
    if l>200: raise ValueError('name')
    name=d[q+6:q+6+l].decode('latin1'); q+=6+l
    c=struct.unpack_from('<12I',d,q); q+=48+36
    sl,nt=struct.unpack_from('<2I',d,q); q+=8
    names=[x.decode('latin1') for x in d[q:q+sl].split(b'\0')[:-1]]
    if len(names)!=nt: raise ValueError('names')
    return nxt,fl,name,c,names,q+sl
def surfs(d,q,end,c,names):
    """surface table: found by its size: c[3] records starting right after c[2] planes"""
    npl,ns=c[2],c[3]
    def rec(p):
        v=struct.unpack_from('<18f',d,p)
        if not all(x==x and abs(x)<1e9 for x in v[:9]): return None
        tex,pl,fl,x,e=struct.unpack_from('<HIIIB',d,p+72)
        if tex>=max(1,len(names)) or pl>=max(1,npl) or e>1: return None
        p+=87; eff=None
        if e:
            l,=struct.unpack_from('<H',d,p); a=d[p+2:p+2+l]; p+=2+l
            l,=struct.unpack_from('<H',d,p); b=d[p+2:p+2+l]; p+=2+l; eff=(a.decode('latin1'),b.decode('latin1'))
        t=d[p:p+4]; return p+4,(tex,fl,x,eff,t,v)
    # unit planes before it
    for s in range(q,min(end,len(d))-16*npl):
        k=s+16*npl
        for j in (0,npl-1):
            a,b,e=struct.unpack_from('<3f',d,s+16*j); u=a*a+b*b+e*e
            if not 0.98<u<1.02: break
        else:
            p=k; out=[]
            try:
                for i in range(ns):
                    r=rec(p)
                    if not r: break
                    p=r[0]; out.append(r[1])
            except struct.error: continue
            if len(out)==ns: return out,p
    return None,None
