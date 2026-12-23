fs=22050
import ctypes as C, numpy as np, subprocess, csv
class Ev(C.Structure): _fields_=[(n,C.c_int32) for n in('kind','ch','t','dur','key','vel','value','a','b','c','shape','flags','type')]+[('_p',C.c_int32),('tempo',C.c_double)]
L=C.CDLL('/tmp/cmplib.so'); L.cl_load.restype=C.c_void_p
M='/tmp/wp/drive_c/KPC/Music'
class Piece:
    def __init__(s,name,song,d='/tmp/cmp1',secs=30):
        s.name=name; s.st=L.cl_load(f'{M}/{song}'.encode(),(name+'.sty').encode()); s.ev=[]; h=open(f'{d}/{name} notes.csv').readline(); s.tempo=float(h.split('tempo ')[1].split(',')[0])
        for r in csv.reader(open(f'{d}/{name} notes.csv')):
            if r[0]=='note': s.ev.append(dict(kind=0,ch=int(r[1]),t=int(r[2]),dur=int(r[3]),key=int(r[4]),vel=int(r[5]),value=int(r[6],16)))
            elif r[0]=='curve': s.ev.append(dict(kind=1,ch=int(r[1]),t=int(r[2]),dur=int(r[3]),type=int(r[7]),shape=int(r[8]),c=int(r[9]),a=int(r[10]),b=int(r[11]),flags=int(r[12])))
        end=secs*s.tempo/60*768; s.ev=[e for e in s.ev if e['t']<end]
        for e in s.ev:
            if e['kind']==0 and e['t']+e['dur']>end: e['dur']=int(end-e['t'])
        s.lead0=-min([0]+[e['t'] for e in s.ev if e['kind']==0])
        for e in s.ev: e['t']+=s.lead0
        raw=subprocess.run(['ffmpeg','-loglevel','error','-i',f'{d}/{name} DirectMusic.wav','-f','s16le','-'],capture_output=True).stdout; s.rec=np.frombuffer(raw,'<i2').astype(float)
    def render(s,solo=-1,secs=31.5,sel=None):
        E=[e for e in s.ev if sel is None or sel(e)]; a=(Ev*max(1,len(E)))(*[Ev(**e) for e in E]); n=int(secs*44100); o=np.zeros(2*n,'<i2'); L.cl_render(C.c_void_p(s.st),a,len(E),solo,o.ctypes.data_as(C.c_void_p),n); o=o.reshape(-1,2).astype(float); return (o[::2].sum(1)[:n//2]+o[1::2].sum(1)[:n//2])/4
def spec(x,a,b,fs=22050): y=x[int(a*fs):int(b*fs)]; Y=np.abs(np.fft.rfft(y*np.hanning(len(y)),1<<18)); return np.fft.rfftfreq(1<<18,1/fs),Y
def lead(p): return -min([0]+[e['t'] for e in p.ev if e['kind']==0])*60/p.tempo/768
def dewarp(r,o,fs=22050,step=.25,win=1.0,first=1200):
    """bring r into step with o; returns warped r and the lag curve"""
    n=min(len(r),len(o)); T=np.arange(win/2,n/fs-win/2,step); best=None; L_=[]
    from numpy.fft import rfft,irfft
    C_=[]; M_=int(.045*fs)
    for t in T:
        i=int((t-win/2)*fs); w=int(win*fs); N=1<<17; x=o[i:i+w]*np.hanning(w); a=max(0,i-M_); y=np.zeros(w+2*M_); seg=r[a:i+w+M_]; y[a-(i-M_):a-(i-M_)+len(seg)]=seg
        c=irfft(rfft(y,N)*np.conj(rfft(x,N)))[:2*M_+1]; C_.append(c/np.sqrt((x**2).sum()*(y**2).sum()+1))
    # best smooth path (Viterbi), at most 0.35 ms per step x3
    C_=np.array(C_); K=C_.shape[1]; J=90; S=C_[0].copy(); B=[]
    for k in range(1,len(C_)):
        P=np.lib.stride_tricks.sliding_window_view(np.pad(S-0,(J,J),constant_values=-9),2*J+1)-abs(np.arange(-J,J+1))*.0015; b=P.argmax(1); B.append(np.arange(K)+b-J); S=P[np.arange(K),b]+C_[k]
    k=S.argmax(); path=[k]
    for b in B[::-1]: k=b[k]; path.append(k)
    path=np.array(path[::-1])-M_; lag=np.interp(np.arange(n)/fs,T,np.convolve(np.pad(path,2,mode='edge'),np.ones(5)/5,'valid')); idx=np.arange(n)+lag; return np.interp(idx,np.arange(len(r)),r),path/fs*1000
