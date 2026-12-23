from dat import *; import pickle,sys
from collections import Counter
def level(f):
    d=open(f,'rb').read(); r=struct.unpack_from('<3I',d)[2]; out=[]; bad=[]
    h=bhdr(d,r); p=h[0]; todo=[(r,h)]; n,=struct.unpack_from('<I',d,p); p+=4
    for i in range(n):
        h=bhdr(d,p); todo.append((p,h)); p=h[0]
    for i,(at,h) in enumerate(todo):
        nxt,fl,name,c,names,q=h
        s,e=surfs(d,q,nxt,c,names)
        if s is None: bad.append((name,c)); continue
        out.append((i,name,fl,c,names,s))
    return n,out,bad
if __name__=='__main__':
    R={}
    for n,f in levels().items():
        try: k,o,b=level(f); R[n]=o; print(n,k,'models',len(o),'read, unread',b[:3],flush=True)
        except Exception as e: print(n,'ERR',repr(e),flush=True)
    pickle.dump(R,open('surf.pkl','wb'))
