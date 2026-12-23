import sys; sys.path.insert(0,'/tmp'); from cl import *
def cmp(n,s,d='/tmp/cmp1',secs=30):
    p=Piece(n,s,d,secs)
    for e in p.ev: e['t']-=p.lead0
    a=(Ev*len(p.ev))(*[Ev(**e) for e in p.ev]); x=np.repeat((np.concatenate([np.zeros(6000),p.rec])/32768).astype('<f4')[:,None],2,1).copy(); L.cl_compare(C.c_void_p(p.st),a,len(p.ev),x.ctypes.data_as(C.c_void_p),len(x),22050,f'{M}/{s}'.encode(),C.c_double(secs))
if __name__=='__main__':
    for q in sys.argv[1:]: cmp(*q.split(','))
