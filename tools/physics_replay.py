"""Runs the game's own server physics (client.exe) on a snapshot, in an emulator (pip install unicorn pefile).
Made for a spawner whose top half was stuck (docs/findings.md, 26 Dec 2026):
    python3 physics_replay.py <snapshot> [frames a second]
TOP and SRV are addresses in that snapshot: the top half (server object) and the server (*0x1d4cc6c).
"""
import os,sys,struct; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from snapshot import Snapshot
import pefile
from unicorn import *
from unicorn.x86_const import *
s=Snapshot(sys.argv[1])
TOP=0x3ba8f54; SRV=0x3b93010; STACK=0x70000000; TEB=0x71000000; STUB=0x72000000; END=STUB+0xff0
class Emu:
    def __init__(self,top=TOP):
        self.top=top
        u=self.u=Uc(UC_ARCH_X86,UC_MODE_32); have=set()
        def m(a,n):
            for p in range(a&~0xfff,(a+n+0xfff)&~0xfff,0x1000):
                if p not in have: u.mem_map(p,0x1000); have.add(p)
        # images first, then the snapshot's pages over them
        for b,z,_,_,o in s.regions:
            if 0x70000000<=b: continue
            if b in have: continue
            u.mem_map(b,(z+0xfff)&~0xfff); have.update(range(b,b+z,0x1000)); u.mem_write(b,s.data[o:o+z])
        for name,base in(('client.exe',0x1ca0000),('object.lto',0x1f2a0000)):
            pe=pefile.PE('/home/claude/bins/'+name)
            if base!=pe.OPTIONAL_HEADER.ImageBase: pe.relocate_image(base)
            im=pe.get_memory_mapped_image()
            for p in range(0,pe.OPTIONAL_HEADER.SizeOfImage,0x1000):
                if base+p not in have: u.mem_map(base+p,0x1000); have.add(base+p); u.mem_write(base+p,im[p:p+0x1000].ljust(0x1000,b'\0')[:0x1000])
            if name=='client.exe':
                self.imp={}
                for d in pe.DIRECTORY_ENTRY_IMPORT:
                    for i in d.imports:
                        k=STUB+0x1000+16*len(self.imp); self.imp[k]=(d.dll,i.name); 
                        for q in (i.address,): u.mem_write(q,struct.pack('<I',k))
        u.mem_map(STACK,0x100000); u.mem_map(TEB,0x1000); u.mem_map(STUB,0x4000)
        u.mem_write(TEB,struct.pack('<I',0xffffffff)); u.mem_write(STUB,b'\xf4'*0x4000)
        u.mem_map(0x73000000,0x1000)
        def desc(b,l,a,fl): return struct.pack('<Q',(l&0xffff)|((b&0xffffff)<<16)|(a<<40)|(((l>>16)&15)<<48)|(fl<<52)|((b>>24)<<56))
        u.mem_write(0x73000000,b'\0'*8+desc(TEB,0xfffff,0x93,0xc)+desc(0,0xfffff,0x93,0xc))
        u.reg_write(UC_X86_REG_GDTR,(0,0x73000000,0xfff,0)); u.reg_write(UC_X86_REG_FS,8)
        for r in (UC_X86_REG_SS,UC_X86_REG_DS,UC_X86_REG_ES): u.reg_write(r,16)
        self.miss=[]
        def imp(u,a,n,x):
            if a>=STUB+0x1000: self.miss.append(self.imp.get(a)); raise UcError(UC_ERR_EXCEPTION)
        u.hook_add(UC_HOOK_CODE,imp,begin=STUB+0x1000,end=STUB+0x3fff)
        # performance counter wrappers: harmless, skip
        u.mem_write(0x1cbda70,b'\xc2\x04\x00'); u.mem_write(0x1cbdb60,b'\xc3')
        u.mem_write(0x1cbdb70,b'\x31\xc0\xc3')
    def call(self,f,*a):
        u=self.u; sp=STACK+0xf0000
        u.mem_write(sp,struct.pack('<I%dI'%len(a),END,*[x&0xffffffff for x in a])); u.reg_write(UC_X86_REG_ESP,sp); u.reg_write(UC_X86_REG_FPCW,0x27f)
        try: u.emu_start(f,END,count=20000000)
        except UcError as e: raise RuntimeError('%s at %x miss %s'%(e,u.reg_read(UC_X86_REG_EIP),self.miss[-1:]))
        return u.reg_read(UC_X86_REG_EAX)
    def f(self,a,n=1): r=struct.unpack('<%df'%n,self.u.mem_read(a,4*n)); return r[0] if n==1 else r
    def w(self,a,*v): self.u.mem_write(a,struct.pack('<%df'%len(v),*v))
    def d(self,a): return struct.unpack('<I',self.u.mem_read(a,4))[0]
    def W(self,a,v): self.u.mem_write(a,struct.pack('<I',v&0xffffffff))
    def place(self,x,y,z):
        """put it there without collisions (flag 8 = teleport)"""
        self.w(STACK+0x100,x,y,z); self.call(0x1d0f1e0,SRV,self.top,STACK+0x100,8|0x20)
    def rise(self,dt,home=(-4732.0,246.03125,-576.0),off=(0,9,0),log=0,dts=None,limit=3.0):
        T=self.top
        self.W(T+0x28,0x1082089); self.place(home[0]+off[0],home[1]+off[1],home[2]+off[2])
        self.w(T+0x7c,0,10.0,0); self.w(T+0x88,0,1750.0,0); self.W(T+0xf4,self.d(T+0xf4)|0x40)
        t=0; n=0; tr=[]
        while True:
            h=dts(n) if dts else dt
            self.w(SRV+0x1f0,h); self.call(0x1cfb360,SRV,T); t+=h; n+=1
            p=self.f(T+0x40,3); v=self.f(T+0x7c,3)
            if log and (n<=log or n%60==0): print(n,round(t,3),[round(q,3) for q in p],[round(q,2) for q in v])
            if not(p[1]<home[1]+128 and t<limit): return p,t,v
            self.w(T+0x7c,v[0],v[1]+h*350,v[2]); self.W(T+0xf4,self.d(T+0xf4)|0x40)
if __name__=='__main__':
    e=Emu(); print(e.rise(1/float(sys.argv[2] if len(sys.argv)>2 else 117.2),log=5))
