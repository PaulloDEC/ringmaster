"""Runs the game's own lens flare code (cshell.dll 0x20056010) on a snapshot, without and with the fix in dinput.dll:
    python3 flare_replay.py <snapshot>
Needs an unstripped dinput.dll at /tmp/dm/dinput.dll (the Makefile's command without -s) (emu_client.py is the Emu class of
physics_replay.py with cshell.dll at 0x20000000 in place of object.lto)."""
import sys,struct,subprocess; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__))); F=sys.argv[1]; sys.argv=['x',F]
from emu_client import *
from unicorn.x86_const import *
nm=dict((l.split()[2],int(l.split()[0],16)) for l in subprocess.check_output(['i686-w64-mingw32-nm','/tmp/dm/dinput.dll'],text=True).splitlines() if len(l.split())==3)
def run(fix,moves):
    e=Emu(); u=e.u
    if fix:
        pe=pefile.PE('/tmp/dm/dinput.dll'); b=pe.OPTIONAL_HEADER.ImageBase; NB=0x7a000000; pe.relocate_image(NB); im=pe.get_memory_mapped_image()
        n=(pe.OPTIONAL_HEADER.SizeOfImage+0xfff)&~0xfff; u.mem_map(NB,n); u.mem_write(NB,im[:n])
        fl=NB+nm['_flare_line']-b; e.W(NB+nm['_g_flare_cs']-b,0x20000000)
        for a,op in((0x200561ea,b'\xff\x90'),(0x20057134,b'\xff\x91')):
            assert bytes(u.mem_read(a,6))==op+b'\x18\x01\0\0'; u.mem_write(a,b'\xe8'+struct.pack('<i',fl-a-5)+b'\x90')
    out={}
    fs=[]; i=-1
    while (i:=s.data.find(struct.pack('<I',0x200fe0b8),i+1))>=0:
        for bb,sz,_,_,o in s.regions:
            if o<=i<o+sz:
                a=bb+i-o
                if s.ok(a,0x38) and s.ok(s.u32(a+0x10),0x150) and s.read(a+4,1)[0]: fs.append(a)
    sh=e.d(0x201c8de8)
    def this(a,dt):
        sp=STACK+0xe0000; u.mem_write(sp,struct.pack('<If',END,dt)); u.reg_write(UC_X86_REG_ESP,sp); u.reg_write(UC_X86_REG_ECX,a); u.reg_write(UC_X86_REG_FPCW,0x27f); u.reg_write(UC_X86_REG_FPTAG,0xffff)
        u.emu_start(0x20056010,END,count=30000000)
    for a in fs:
        o=s.u32(a+0x10)
        for t in range(6): this(a,0.26)
        al=e.u.mem_read(o+59,1)[0]; out[tuple(round(x) for x in s.vec(o+64))]=('state',e.d(a+0x20),'visible',e.d(o+40)&1,'alpha',al)
    return out
A=run(0,None); B=run(1,None)
for k in A: print(k,'before',A[k],'after',B[k], '<-- changed' if A[k]!=B[k] else '')
