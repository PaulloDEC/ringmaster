import struct,pickle,numpy as np
from dat import *
def models(d):
    objects(d); p,=struct.unpack_from('<I',d,8); out=[]
    h=bhdr(d,p); out.append(h); q=h[0]; n,=struct.unpack_from('<I',d,q); q+=4
    for _ in range(n):
        h=bhdr(d,q); out.append(h); q=h[0]
    return out
def geom(d,h):
    """-> surfaces, polys [(surface, [point])], points, planes, texture names"""
    nxt,fl,name,c,names,q=h
    s,p=surfs(d,q,nxt,c,names)
    if s is None: return None
    npt,npl,ns,npo,nv=c[1],c[2],c[3],c[5],c[7]
    cnt=None
    for a in range(q,q+64):
        v=d[a:a+2*npo]
        if sum(v[0::2])==nv and all(x>=3 for x in v[0::2]): cnt=list(zip(v[0::2],v[1::2])); break
    if not cnt: return None
    sz=sum(87+4+(4+len(e[0])+len(e[1]) if e else 0) for _,_,_,e,_,_ in s)
    pl=np.frombuffer(d,'<f4',4*npl,p-sz-16*npl).reshape(npl,4)
    polys=[]
    for a,b in cnt:
        sf,=struct.unpack_from('<I',d,p+12); p+=16
        idx=[struct.unpack_from('<H',d,p+5*k)[0] for k in range(a+b)]; p+=5*(a+b)
        polys.append((sf,idx[:a]))
    # points: 12 bytes each, found by the first polygons lying on their planes
    tests=[(pl[s[sf][2]] if 0 else None,sf,idx) for sf,idx in polys[:12]]
    raw=np.frombuffer(d,np.uint8)
    for q0 in range(p,nxt-12*npt+1):
        ok=True
        for sf,idx in polys[:12]:
            pp=[struct.unpack_from('<3f',d,q0+12*i) for i in idx]
            if not all(x==x and abs(x)<65536 for v in pp for x in v): ok=False; break
            a=np.array(pp); u=a[1:]-a[0]
            if not (abs(u).max(axis=1)>1e-3).all(): ok=False; break
            _,sv,_=np.linalg.svd(u,full_matrices=False)
            if len(sv)>2 and sv[2]>0.2: ok=False; break
            if sv[1]<1e-3 or abs(a).max()<1: ok=False; break
        if ok: 
            P=np.frombuffer(d,'<f4',3*npt,q0).reshape(npt,3)
            if np.isfinite(P).all() and abs(P).max()<65536: return s,polys,P,pl,names
    return None
if __name__=='__main__':
    import sys
    d=open(levels()[sys.argv[1]],'rb').read()
    for h in models(d):
        if h[2] in('','sky','mirror1','PortalBrush0','ground','mount'):
            g=geom(d,h)
            if not g: print(h[2],'fail',h[3]); continue
            s,po,P,pl,_=g
            print(repr(h[2]),len(po),P.min(0),P.max(0))
