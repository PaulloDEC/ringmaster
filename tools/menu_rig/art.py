import re,os,subprocess
from PIL import Image,ImageDraw,ImageFont
G='/tmp/wp/drive_c/KPC'
b=open('/home/claude/bins/cshell.dll','rb').read()
names=sorted(set(x.decode().lower() for x in re.findall(rb'menu/[a-zA-Z0-9_]+\.pcx',b)))
for p in ('menu/optscroll_left','menu/optscroll_right'):
    names+= [p+s+'.pcx' for s in('_n','_mo','_d','_e')]
f=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',14)
for n in names:
    b=os.path.basename(n)[:-4]
    if b in('basemenu','titlescreen'): w,h=640,480
    elif 'dialog_window' in b: w,h=360,200
    elif 'sliderbar' in b: w,h=160,16
    elif 'slider' in b: w,h=12,16
    elif 'checkbox' in b or 'optscroll' in b or 'scrollb' in b or 'listbox' in b or 'pointer' in b or 'bracket' in b: w,h=16,16
    else: w,h=150,24
    im=Image.new('RGB',(w,h),(0,0,40) if w==640 else (40,40,40) if b.endswith('_n') else (120,60,0)); d=ImageDraw.Draw(im)
    if w==150: d.text((4,3),b,fill=(255,255,0),font=f)
    if 'checked' in b and 'un' not in b: d.line((2,2,13,13),fill=(0,255,0),width=3); d.line((13,2,2,13),fill=(0,255,0),width=3)
    elif b.startswith('checkbox'): d.rectangle((1,1,14,14),outline=(255,255,255))
    elif w in(12,16): d.rectangle((0,0,w-1,h-1),outline=(0,255,255))
    p=os.path.join(G,n); os.makedirs(os.path.dirname(p),exist_ok=True)
    im.quantize(32).save(p)
print(len(names))
