import numpy as np,sys
from geo import *
def tris(g,O=None):
    s,po,P,pl,nm=g; T=[];F=[];N=[]
    for sf,idx in po:
        fl=s[sf][1]
        if fl&4: continue
        for k in range(1,len(idx)-1): T.append(P[[idx[0],idx[k],idx[k+1]]]); F.append(fl); N.append(nm[s[sf][0]].split('\\')[-1])
    return np.array(T),np.array(F),N
def cast(T,o,d):
    a=T[:,0];e1=T[:,1]-a;e2=T[:,2]-a;h=np.cross(d,e2);det=(e1*h).sum(1)
    ok=abs(det)>1e-9; det=np.where(ok,det,1); s=o-a; u=(s*h).sum(1)/det; q=np.cross(s,e1); v=(q@d)/det; t=(e2*q).sum(1)/det
    ok&=(u>=0)&(v>=0)&(u+v<=1)&(t>1)
    # one-sided: keep faces seen from the front only (both signs tested by caller)
    if not ok.any(): return None
    t=np.where(ok,t,1e18); i=t.argmin(); return i,t[i],det[i]
from collections import Counter
for L in sys.argv[1:]:
    d=open(levels()[L],'rb').read(); main=None
    for h in models(d):
        if h[2]=='':
            main=geom(d,h)
            if not main: print(L,'main fail'); break
            T,F,N=tris(main); continue
        if h[2] not in('mirror1','PortalBrush0'): continue
        g=geom(d,h)
        if not g: continue
        s,po,P,pl,nm=g
        for sf,idx in po:
            if not(s[sf][1]&0x80000) or s[sf][1]&4: continue
            Q=P[idx]; c=Q.mean(0); n=np.cross(Q[1]-Q[0],Q[2]-Q[0]); n/=np.linalg.norm(n)
            best=None
            for sg in(1,-1):
                C=Counter(); ds=[]
                r=np.random.RandomState(1)
                hit=cast(T,c+n*sg*2,n*sg); 
                for _ in range(300):
                    tg=Q[r.randint(len(Q))]*.5+c*.5
                    side=np.cross(n,[0,1,0]); eye=c+n*sg*r.uniform(60,260)+side*r.uniform(-80,80)+np.array([0,r.uniform(-10,30),0])
                    dr=(tg-eye); dr/=np.linalg.norm(dr); rd=dr-2*(dr@n)*n
                    x=cast(T,tg+rd*2,rd)
                    if x is None: C['nothing']+=1
                    elif F[x[0]]&0x10: C['SKY']+=1
                    else: C['wall '+N[x[0]]]+=1; ds.append(x[1])
                print(L,h[2],hex(s[sf][1]),s[sf][3],'c',c.round(),'n',(n*sg).round(2),C.most_common(4),'median dist',np.median(ds) if ds else None)
