import sys; sys.path.insert(0,'/tmp'); from cl import *
import re,glob,os
clean='boss1-1 boss1-2 boss1-3 boss2-1 boss2-2 boss2-4 boss3-1 boss3-2 boss3-3 boss3-4 boss4-1 boss4-2 song5-1 song5-2 song5-3 song5-8'.split()
rep={r[0]:r for r in [l.split() for l in open('/tmp/cmp2/report.txt')] if len(r)>5}
names=[os.path.basename(f)[:-4] for f in sorted(glob.glob('/tmp/cmp2/*-*.txt'))]+['menus1']
edges=np.geomspace(60,6000,19)
def bands(x,H=1102,N=2205):
    n=(len(x)-N)//H; F=np.lib.stride_tricks.sliding_window_view(x,N)[::H][:n]*np.hanning(N); P=np.abs(np.fft.rfft(F))**2; f=np.fft.rfftfreq(N,1/fs); return np.array([P[:,(f>=a)&(f<b)].mean(1) for a,b in zip(edges,edges[1:])]).T
D='/tmp/cmp2'
out={}
for n in names:
    if n=='boss1-4': continue
    song=re.split('-',n)[0]
    fold=next((d for d in os.listdir(M) if d.lower()==song.lower()),None) or next(d for d in os.listdir(M) if any(f.lower()==n.lower()+'.sty' for f in os.listdir(f'{M}/{d}')))
    try: p=Piece(n,fold,D)
    except Exception as e: print(n,'ERR',e); continue
    r=p.render()*1.0; o=p.rec
    m=min(len(r),len(o)); N=1<<21
    c=np.fft.irfft(np.fft.rfft(o,N)*np.conj(np.fft.rfft(r,N))); K=int(1.2*fs); c=np.concatenate([c[-K:],c[:K]]); lag=c.argmax()-K
    r2=np.roll(np.pad(r,(0,max(0,len(o)-len(r)))),lag)[:len(o)]
    a,b=max(0,lag)+2000,int(29*fs); R,O=bands(r2[a:b]),bands(o[a:b])
    d=10*np.log10((R+1e-3)/(O+1e-3)); ok=R>R.max()*1e-5
    q=[np.percentile(d[ok[:,k],k],90) if ok[:,k].sum()>40 else np.nan for k in range(len(edges)-1)]
    w=R.sum(0)/R.sum(); out[n]=q; g=(r2[a:b]*o[a:b]).sum()/(r2[a:b]**2).sum()
    print(f"{n:13} {'clean' if n in clean else 'TALK '} lag {lag/fs:+.3f} proj {20*np.log10(max(g,1e-3)):+5.1f} p90 mean {np.nanmean(q):+5.1f} |",' '.join('  .' if v!=v else '%+3.0f'%v for v in q),flush=True)
