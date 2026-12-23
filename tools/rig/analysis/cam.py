import sys
Ls=sys.argv[1:]; sys.argv=sys.argv[:1]
from refl import *
def castf(T,NN,o,d,tmin=.5):
    a=T[:,0];e1=T[:,1]-a;e2=T[:,2]-a;h=np.cross(d,e2);det=(e1*h).sum(1)
    ok=abs(det)>1e-9; det=np.where(ok,det,1); s=o-a; u=(s*h).sum(1)/det; q=np.cross(s,e1); v=(q@d)/det; t=(e2*q).sum(1)/det
    ok&=(u>=-1e-4)&(v>=-1e-4)&(u+v<=1.0001)&(t>tmin)&((NN@d)<0)
    if not ok.any(): return None
    t=np.where(ok,t,1e18); i=t.argmin(); return i,t[i]
for L in Ls:
    d=open(levels()[L],'rb').read(); ms=models(d); g0=geom(d,ms[0]); ob=objects(d)[0]
    T=[];F=[];N=[];NN=[]
    for hh in ms:
        if hh[2].lower() in('sky','cnodevolume','clouds','clouds2','ground','mount','moon','clouds3') : continue
        g=geom(d,hh)
        if not g: print('no geom',hh[2]); continue
        s,po,P,pl,nm=g
        for sf,idx in po:
            if s[sf][1]&4 or 'nodevolume' in nm[s[sf][0]].lower() or hh[2].startswith('CNode'): continue
            if s[sf][1]&0x80000:
                if s[sf][3] : Q=P[idx]; n=np.cross(Q[1]-Q[0],Q[2]-Q[0]); n=n/np.linalg.norm(n)
                continue
            for k in range(1,len(idx)-1):
                T.append(P[[idx[0],idx[k],idx[k+1]]]);F.append(s[sf][1]);N.append((hh[2]or'main')+':'+nm[s[sf][0]].split('\\')[-1]+('(SKY)' if s[sf][1]&16 else ''));NN.append(np.cross(P[idx[k]]-P[idx[0]],P[idx[k+1]]-P[idx[0]]))
    TT=Counter();SHOW=len(Ls)==1;T=np.array(T);NN=np.array(NN); c=Q.mean(0)
    for k,p in ob:
        if 'Camera' not in k: continue
        e=np.array(p['Pos']); v=c-e
        if (e-c)@n<=0: continue
        vis=0;C=Counter()
        for q in range(-6,7):
          for r in range(-6,7):
            w=c+(q/8)*(Q[0]-c)+(r/8)*np.cross(n,Q[0]-c); dr=w-e; L0=np.linalg.norm(dr); dr/=L0
            h=castf(T,NN,e,dr)
            if h and h[1]<L0-1: continue
            vis+=1; rd=dr-2*(dr@n)*n; h=castf(T,NN,w,rd)
            C[N[h[0]] if h else 'nothing']+=1
        if vis>20: TT.update(C)
        if vis>20 and SHOW: print(L,p['Name'],e.round(),'sees',vis,'/169 of the glass; reflects',C.most_common(4))
    print(L,'all cameras together:',[(k,round(100*v/sum(TT.values()))) for k,v in TT.most_common(7)])
