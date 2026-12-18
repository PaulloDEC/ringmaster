#!/usr/bin/env python3
"""Flatten the Direct3D state calls reachable from a function, in source order.

usage: trace_states.py DECOMP_DIR ROOT [maxdepth]
Prints, per function, the control-flow lines (if/else/loops) and every
SetRenderState / SetTextureStageState / SetTexture / DrawPrimitive line, recursing
into callees that (transitively) touch device state. Values are annotated with
their D3D6 names. Reference tool for docs/render-state-map.md.
"""
import os, re, sys

D = sys.argv[1]
ROOT = sys.argv[2]
MAXD = int(sys.argv[3]) if len(sys.argv) > 3 else 6

BLEND = {1: 'ZERO', 2: 'ONE', 3: 'SRCCOLOR', 4: 'INVSRCCOLOR', 5: 'SRCALPHA', 6: 'INVSRCALPHA',
         7: 'DESTALPHA', 8: 'INVDESTALPHA', 9: 'DESTCOLOR', 10: 'INVDESTCOLOR', 11: 'SRCALPHASAT'}
CMP = {1: 'NEVER', 2: 'LESS', 3: 'EQUAL', 4: 'LESSEQUAL', 5: 'GREATER', 6: 'NOTEQUAL', 7: 'GREATEREQUAL', 8: 'ALWAYS'}
TOP = {1: 'DISABLE', 2: 'SELECTARG1', 3: 'SELECTARG2', 4: 'MODULATE', 5: 'MODULATE2X', 6: 'MODULATE4X', 7: 'ADD',
       8: 'ADDSIGNED', 9: 'ADDSIGNED2X', 10: 'SUBTRACT', 11: 'ADDSMOOTH', 12: 'BLENDDIFFUSEALPHA',
       13: 'BLENDTEXTUREALPHA', 14: 'BLENDFACTORALPHA', 15: 'BLENDTEXTUREALPHAPM', 16: 'BLENDCURRENTALPHA',
       17: 'PREMODULATE', 18: 'MODULATEALPHA_ADDCOLOR', 19: 'MODULATECOLOR_ADDALPHA'}
TMB = {1: 'DECAL', 2: 'MODULATE', 3: 'DECALALPHA', 4: 'MODULATEALPHA', 5: 'DECALMASK', 6: 'MODULATEMASK', 7: 'COPY', 8: 'ADD'}
CULL = {1: 'NONE', 2: 'CW', 3: 'CCW'}
FOGM = {0: 'NONE', 1: 'EXP', 2: 'EXP2', 3: 'LINEAR'}


def ta(v):
    names = {0: 'DIFFUSE', 1: 'CURRENT', 2: 'TEXTURE', 3: 'TFACTOR'}
    s = names.get(v & 0xf, hex(v & 0xf))
    if v & 0x10: s += '|COMPLEMENT'
    if v & 0x20: s += '|ALPHAREPLICATE'
    return s


RS_VAL = {'SRCBLEND': BLEND, 'DESTBLEND': BLEND, 'ZFUNC': CMP, 'ALPHAFUNC': CMP, 'TEXTUREMAPBLEND': TMB,
          'CULLMODE': CULL, 'FOGTABLEMODE': FOGM}
TS_VAL = {'COLOROP': TOP, 'ALPHAOP': TOP}


def annotate(line):
    m = re.search(r'SetRenderState\)\(g_D3DDevice,D3DRS_(\w+),([^)]*)\)', line)
    if m:
        st, v = m.group(1), m.group(2).strip()
        tab = RS_VAL.get(st)
        try:
            iv = int(v, 0)
            if tab and iv in tab: return f'{line}   // {st} = {tab[iv]}'
        except ValueError:
            pass
        return line
    m = re.search(r'SetTextureStageState\)\(g_D3DDevice,([^,]+),D3DTSS_(\w+),([^)]*)\)', line)
    if m:
        st, v = m.group(2), m.group(3).strip()
        try:
            iv = int(v, 0)
            if st in TS_VAL and iv in TS_VAL[st]: return f'{line}   // {TS_VAL[st][iv]}'
            if 'ARG' in st: return f'{line}   // {ta(iv)}'
        except ValueError:
            pass
    return line


funcs = {}
for fn in os.listdir(D):
    m = re.match(r'([0-9a-f]{8})_(.+)\.c$', fn)
    if not m: continue
    body = open(os.path.join(D, fn)).read()
    funcs[m.group(2)] = (m.group(1), body)
addr2name = {v[0]: k for k, v in funcs.items()}

STATE = re.compile(r'lpVtbl->(SetRenderState|SetTextureStageState|SetTexture|DrawPrimitive|DrawIndexedPrimitive|SetTransform|BeginScene|EndScene)\b')
CTRL = re.compile(r'^\s*(if|else|\} else|while|do|for|switch|case|default|return)\b|^\s*\}\s*(while|else)')
CALL = re.compile(r'\b(FUN_[0-9a-f]{8}|[A-Za-z_][A-Za-z0-9_]*)\b')  # calls and function pointers passed as values

touch = {}


def touches(name, seen=()):
    if name in touch: return touch[name]
    if name not in funcs or name in seen: return False
    body = funcs[name][1]
    r = bool(STATE.search(body))
    if not r:
        for c in set(CALL.findall(body.split('\n{', 1)[-1])):
            if c != name and c in funcs and touches(c, seen + (name,)):
                r = True; break
    touch[name] = r
    return r


def walk(name, depth, stack):
    addr, body = funcs[name]
    ind = '  ' * depth
    print(f'{ind}== {name} @ {addr}')
    lines = body.split('\n')
    start = next((i for i, l in enumerate(lines) if l.strip() == '{'), 0)
    for l in lines[start:]:
        s = l.rstrip()
        if STATE.search(s):
            print(ind + '  ' + annotate(s.strip()))
            continue
        called = [c for c in CALL.findall(s) if c in funcs and c != name and touches(c)]
        if CTRL.search(s) and not called:
            print(ind + '  ' + s.strip())
        for c in called:
            if CTRL.search(s): print(ind + '  ' + s.strip())
            if c in stack or depth >= MAXD:
                print(f'{ind}  -> {c} (see above)')
            else:
                walk(c, depth + 1, stack + (c,))


root = ROOT if ROOT in funcs else addr2name.get(ROOT.lower().replace('0x', ''), ROOT)
walk(root, 0, (root,))
