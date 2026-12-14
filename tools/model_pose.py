import sys,struct,math; sys.path.insert(0,'.')
import numpy as np
from explore import s
def qmat(q):
    x,y,z,w=q
    return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
def M(R=np.eye(3),t=(0,0,0)):
    m=np.eye(4); m[:3,:3]=R; m[:3,3]=t; return m
F=np.diag([1,1,-1,1.0])
def model_world(o, flip=F):
    md=s.u32(o+352)
    anims=s.u32(md+0xfc); ai=s.u32(o+0x178); tm=s.u32(o+0x180)
    a=s.u32(anims+4*ai); kf=s.u32(a+0x34); nk=s.u32(a+0x38)
    times=[s.u32(kf+44*i) for i in range(nk)]
    A=0
    while A+1<nk and times[A+1]<=tm: A+=1
    B=min(A+1,nk-1); t=0 if B==A else (tm-times[A])/(times[B]-times[A])
    nodes=s.u32(md+0x84); nn=s.u32(md+0x88); anodes=s.u32(a+0x40)
    # parents by preorder
    parent=[-1]*nn; stack=[]
    for i in range(nn):
        nd=s.u32(nodes+4*i)
        while stack and stack[-1][1]==0: stack.pop()
        if stack: parent[i]=stack[-1][0]; stack[-1][1]-=1
        stack.append([i,s.u32(nd+0x34)])
    G=[None]*nn; info=[]
    for i in range(nn):
        an=s.u32(anodes+4*i); tr=s.u32(an+0x28)
        pa=np.array(s.vec(tr+28*A,3)); qa=np.array(s.vec(tr+28*A+12,4))
        pb=np.array(s.vec(tr+28*B,3)); qb=np.array(s.vec(tr+28*B+12,4))
        if np.dot(qa,qb)<0: qb=-qb
        q=qa*(1-t)+qb*t; L=np.eye(4)
        if np.linalg.norm(q)>1e-3: q/=np.linalg.norm(q); L=M(qmat(q),pa*(1-t)+pb*t)
        G[i]=(G[parent[i]] if parent[i]>=0 else flip)@L
    nv=s.u32(md+0xa0); vb=s.u32(md+0x9c)
    P=np.zeros((nv,3))
    for v in range(nv):
        b=s.read(vb+28*v,28); p=struct.unpack('<3f',b[:12]); n=b[23]
        P[v]=(G[n]@np.array([*p,1]))[:3]
    # deform
    for i in range(nn):
        nd=s.u32(nodes+4*i); fl=(s.u32(nd+0x28)>>16)&7
        if fl&4:
            an=s.u32(s.u32(a+0x40)+4*i); cv=s.u32(an+8); sc=np.array(s.vec(an+0x10,3)); tr=np.array(s.vec(an+0x1c,3))
            dv=s.u32(nd+0x1c); dn=s.u32(nd+0x20)
            for j in range(dn):
                vi=struct.unpack('<H',s.read(dv+2*j,2))[0]
                ba=np.array(list(s.read(cv+(A*dn+j)*3,3)),float); bb=np.array(list(s.read(cv+(B*dn+j)*3,3)),float)
                lp=(ba*(1-t)+bb*t)*sc+tr
                P[vi]=(G[parent[i]]@np.array([*lp,1]))[:3]
    pos=np.array(s.vec(o+64,3)); R=qmat(s.vec(o+76,4)); scl=np.array(s.vec(o+92,3))
    W=(R@(P*scl).T).T+pos
    return W, (A,B,t)
if __name__=='__main__':
    for o in (0x34ddedc,0x34df140,0x34def94,0x34df2ec,0x34dc270,0x34de234,0x34de58c):
        W,fr=model_world(o)
        print(hex(o), s.read(s.u32(s.u32(o+352)+12),40).split(b'\0')[0], fr, 'pos',[round(x,1) for x in s.vec(o+64,3)], 'min',W.min(0).round(1),'max',W.max(0).round(1))
