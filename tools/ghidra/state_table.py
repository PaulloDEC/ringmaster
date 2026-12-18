#!/usr/bin/env python3
"""Per function (reachable from ROOT, calls and function pointers), list its own device-state writes once.
usage: state_table.py DECOMP_DIR ROOT"""
import os, re, sys
sys.path.insert(0, os.path.dirname(__file__))
D, ROOT = sys.argv[1], sys.argv[2]
from importlib import util
spec = util.spec_from_file_location('ts', os.path.join(os.path.dirname(__file__), 'trace_states.py'))
funcs = {}
for fn in os.listdir(D):
    m = re.match(r'([0-9a-f]{8})_(.+)\.c$', fn)
    if m: funcs[m.group(2)] = (m.group(1), open(os.path.join(D, fn)).read())
CALL = re.compile(r'\b(FUN_[0-9a-f]{8}|[A-Za-z_][A-Za-z0-9_]*)\b')
ST = re.compile(r'lpVtbl->(SetRenderState|SetTextureStageState)\)\(g_D3DDevice,(?:(\w+),)?(D3D\w+),([^)]*)\)')
order, seen = [], set()
def visit(n, d):
    if n in seen or n not in funcs: return
    seen.add(n); order.append((n, d))
    body = funcs[n][1].split('\n{', 1)[-1]
    for c in CALL.findall(body):
        if c in funcs and c != n: visit(c, d + 1)
visit(ROOT, 0)
for n, d in order:
    body = funcs[n][1]
    w = []
    for m in ST.finditer(body):
        k = (m.group(2) + ':' if m.group(2) else '') + m.group(3).replace('D3DRS_', '').replace('D3DTSS_', 'TSS_') + '=' + m.group(4).strip()
        if k not in w: w.append(k)
    if w: print(f"{funcs[n][0]} {n} (depth {d}): " + ', '.join(w))
