import pefile,capstone,struct,re,sys
name=sys.argv[1]
pe=pefile.PE('/home/claude/bins/'+name); B=pe.OPTIONAL_HEADER.ImageBase; m=bytes(pe.get_memory_mapped_image())
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32); md.skipdata=True
def strat(v):
    if not B<=v<B+len(m)-4: return ''
    s=m[v-B:v-B+60].split(b'\0')[0]
    return '"'+s.decode()+'"' if len(s)>3 and all(32<=c<127 for c in s) else ''
for a in sys.argv[2:]:
    a,n=a.split(':'); a=int(a,16); n=int(n,16); print('--',hex(a))
    for i in md.disasm(m[a-B:a-B+n],a):
        x=' '.join(strat(int(h,16)) for h in re.findall(r'0x[0-9a-f]{7,8}',i.op_str))
        print(hex(i.address),i.mnemonic,i.op_str,x)
