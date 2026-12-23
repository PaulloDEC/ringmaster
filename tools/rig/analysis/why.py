import sys
sys.argv=sys.argv[:1]
from refl import *
from collections import Counter
import refl
def facing(T):
    n=np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]); return n
for L in ('R1M0','R2M0','R3M0','R4M0','R1M4C','R2M3C','R2M4C','R3M4B','R4M4B','R1M1B','R1M2C','R1M3C','R1M4B','R2M1C','R2M2C','R3M1B','R3M2B','R3M3C','R4M1C','R4M2C','R4M3B','TUTORIAL','R5M1A'):
    d=open(levels()[L],'rb').read(); ms=models(d); g0=geom(d,ms[0])
    ob=objects(d)[0]
    cams=[(k,p.get('Name'),tuple(round(x) for x in p['Pos'])) for k,p in ob if 'amera' in k or k in('GameStartPoint','CGameStartPoint')]
    hd=ms[0][3]
    for h in ms[1:]:
        g=geom(d,h)
        if not g: continue
        s,po,P,pl,nm=g
        for sf,idx in po:
            e=s[sf]
            if e[1]&0x80000 and not e[1]&4 and e[3] and e[3][0].lower()=='mirror':
                Q=P[idx]; n=pl[e[2]][:3]
                o=[(k,{q:v for q,v in p.items() if q not in('Rotation','GroupName')}) for k,p in ob if p.get('Name')==h[2]]
                print(L,'vislist',hd[8],hd[9],'nplanes',hd[2],h[2],hex(h[1]),repr(e[3][1]),'centre',Q.mean(0).round(),'normal',n.round(2),'| owner',[(k,p.get('Pos'),) for k,p in o],'| cams',Counter(k for k,_,_ in cams).most_common(3))
    wp=[p for k,p in ob if k=='WorldProperties']
    if wp: print('    ',{q:v for q,v in wp[0].items() if 'Fog' in q or q in('FarZ','AmbientLight','ConsoleCommands','VisContainerSize')})
