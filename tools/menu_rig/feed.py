import re,os,subprocess,sys
from PIL import Image
G='/tmp/wp/drive_c/KPC'
import struct
from PIL import ImageDraw,ImageFont
def font(t,big):
    f=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',18 if big else 9); h=22 if big else 11
    w=[0]*256; x=[0]*256; X=1
    im=Image.new('RGB',(8000 if big else 4000,h),(255,0,255)); d=ImageDraw.Draw(im); d.fontmode='1'
    for c in range(33,256):
        g=chr(c) if c<127 else '?'; n=max(2,int(f.getlength(g))+1); d.text((X,0),g,fill=(230,230,230),font=f); w[c]=n; x[c]=X; X+=n+1
    im=im.crop((0,0,(X+3)&~3,h)).quantize(16); name=os.path.basename(t)[:-4]+'.pcx'
    im.save(t[:-4]+'.pcx'); b=name.encode().ljust(256,b'\0')+struct.pack('<256h',*w)+struct.pack('<256h',*x)+b'\0'*4+struct.pack('<4i',255,0,255,6)
    open(t,'wb').write(b.ljust(0x51c,b'\0'))
made=0
for it in range(int(sys.argv[1])):
    subprocess.run(['bash','/tmp/drive.sh','4'],env=dict(os.environ,DBG='-all,+file')); subprocess.run('sleep 5; DISPLAY=:98 import -window root -resize 900x /tmp/p%d.png; pkill -f CLIENT.EXE; sleep 2'%it,shell=True)
    o=open('/tmp/kpc.out','rb').read().decode('latin1')
    want=[]
    for m in re.finditer(r'L"C:\\\\KPC\\\\([^"]+)"',o):
        p=m[1].replace('\\\\','/')
        if p.lower().startswith('kpcpatch.rez') : continue
        if p not in want: want.append(p)
    new=[];other=[]
    for p in want:
        # case-insensitive existence
        cur=G; ok=True
        for part in p.split('/'):
            l={x.lower():x for x in (os.listdir(cur) if os.path.isdir(cur) else [])}
            if part.lower() in l: cur=os.path.join(cur,l[part.lower()])
            else: ok=False; break
        if ok: continue
        if p.lower().endswith('.pcx'):
            t=os.path.join(G,p.lower()); os.makedirs(os.path.dirname(t),exist_ok=True)
            big=p.lower().startswith('menu/') and ('base' in p.lower() or 'back' in p.lower())
            Image.new('P',(640,480) if big else (64,32),7).save(t); new.append(p)
        elif p.lower().endswith('.pcf'):
            t=os.path.join(G,p.lower()); os.makedirs(os.path.dirname(t),exist_ok=True); font(t,'menu' in p.lower() or 'numbers' in p.lower()); new.append(p)
        else: other.append(p)
    print(it,'pcx made',len(new),new[:8],'| other missing',[x for x in other if not x.lower().endswith(('.dll','.drv','.acm'))][-8:])
    e=open(G+'/error.log').read().splitlines(); print('   ',[l for l in e if 'binding' not in l and 'finding' not in l][-6:]); r=open(G+'/ringmaster_ren.log').read(); print('   ',r.splitlines()[-1][:150], 'CRASH' in r, r.count('Start3D #'))
    if not new: break
