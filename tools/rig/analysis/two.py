import sys; sys.path.insert(0,'/tmp'); from cl import *
from PIL import Image, ImageDraw
rows=[]
for q in sys.argv[2:]:
    n,s=q.split(','); p=Piece(n,s,'/tmp/cmp2'); r=p.render()
    for t,x in((n+' DirectMusic',p.rec),(n+' ours',r)):
        N=1024;H=max(1,len(x)//1100);F=np.lib.stride_tricks.sliding_window_view(x,N)[::H]*np.hanning(N); P=20*np.log10(np.abs(np.fft.rfft(F))+1)-20
        f=np.geomspace(3,511,130).astype(int); im=np.clip((P[:,f].T[::-1])/100*255,0,255).astype('uint8'); I=Image.fromarray(im); ImageDraw.Draw(I).text((4,2),t,fill=255); rows.append(I)
W=max(i.width for i in rows); o=Image.new('L',(W,132*len(rows)))
for k,i in enumerate(rows): o.paste(i,(0,132*k))
o.save(sys.argv[1])
