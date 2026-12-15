import sys,struct; sys.path.insert(0,'.')
import numpy as np
from explore import s
from model import qmat, M
def nodes_world(o, flip, tov=None):
    md=s.u32(o+352); anims=s.u32(md+0xfc)
    aA,kA,aB,kB=[s.u32(o+x) for x in (0x16c,0x170,0x178,0x17c)]; t=s.f32(o+0x184) if tov is None else tov
    anA=s.u32(anims+4*aA); anB=s.u32(anims+4*aB)
    nodes=s.u32(md+0x84); nn=s.u32(md+0x88)
    parent=[-1]*nn; st=[]
    for i in range(nn):
        nd=s.u32(nodes+4*i)
        while st and st[-1][1]==0: st.pop()
        if st: parent[i]=st[-1][0]; st[-1][1]-=1
        st.append([i,s.u32(nd+0x34)])
    G=[None]*nn; names=[]
    for i in range(nn):
        trA=s.u32(s.u32(s.u32(anA+0x40)+4*i)+0x28); trB=s.u32(s.u32(s.u32(anB+0x40)+4*i)+0x28)
        pa=np.array(s.vec(trA+28*kA,3)); qa=np.array(s.vec(trA+28*kA+12,4)); pb=np.array(s.vec(trB+28*kB,3)); qb=np.array(s.vec(trB+28*kB+12,4))
        if qa@qb<0: qb=-qb
        q=qa+(qb-qa)*t; L=np.eye(4)
        if np.linalg.norm(q)>1e-3: L=M(qmat(q/np.linalg.norm(q)),pa+(pb-pa)*t)
        G[i]=(G[parent[i]] if parent[i]>=0 else flip)@L
        names.append(s.read(s.u32(s.u32(nodes+4*i)),12).split(b'\0')[0].decode())
    pos=np.array(s.vec(o+64,3)); R=qmat(s.vec(o+76,4)); sc=np.array(s.vec(o+92,3))
    return {names[i]:(R@(G[i][:3,3]*sc))+pos for i in range(nn)}
FX=np.diag([-1,1,1,1.])
for tv in (None,0,0.25,0.5,0.75,1):
    W=nodes_world(0x183d82c,FX,tv); p=np.array(s.vec(0x183d9d8+64,3))
    T=nodes_world(0x183d9d8,FX,tv); h=np.array(s.vec(0x183dd30+64,3))
    print(tv, 'torso-waist',round(float(np.linalg.norm(W['Waist']-p)),2),'head-headnode',round(float(np.linalg.norm(T['Head']-h)),2), (W['Waist']-p).round(2))
