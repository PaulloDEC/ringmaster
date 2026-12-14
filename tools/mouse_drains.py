import re,sys,statistics as st
pat=re.compile(r'drain (\d+) dt=([\d.]+)ms took=([\d.]+)ms backlog=(-?\d+) calls=(\d+) raw=(\d+) given=(\d+)(.*?) ts=(-?)(\d+)\.\.(\d+) gap=(\d+)ms lag=(-?\d+)ms ovf=(\d+)')
for f in sys.argv[1:]:
    rows=[]
    for line in open(f,errors='replace'):
        m=pat.search(line)
        if not m: continue
        d=dict(i=int(m[1]),dt=float(m[2]),backlog=int(m[4]),raw=int(m[6]),given=int(m[7]),gap=int(m[12]),lag=int(m[13]),ovf=int(m[14]),ts0=int(m[10]),ts1=int(m[11]))
        s=m[8]; d['x']=int(re.search(r'ofs4=([+-]\d+)',s)[1]) if 'ofs4=' in s else 0
        d['y']=int(re.search(r'ofs0=([+-]\d+)',s)[1]) if 'ofs0=' in s else 0
        rows.append(d)
    mv=[r for r in rows if r['raw']>0]
    print(f"\n=== {f.split('/')[-1]}: {len(rows)} drains, {len(mv)} with mouse events")
    dts=[r['dt'] for r in rows[5:]]
    print(f" frame dt: median {st.median(dts):.2f}ms  p99 {sorted(dts)[int(len(dts)*.99)]:.1f}  max {max(dts):.1f}  frames>25ms: {sum(d>25 for d in dts)}")
    print(f" events/frame (moving): median {st.median([r['raw'] for r in mv])}  max {max(r['raw'] for r in mv)}  given==raw always: {all(r['given']==r['raw'] for r in rows) if 'off' in f else 'n/a (coalesced)'}")
    print(f" backlog max {max(r['backlog'] for r in rows)} (buffer 64)  overflow frames: {sum(r['ovf']>0 for r in rows)}")
    print(f" lag>0 frames: {sum(r['lag']>0 for r in mv)} of {len(mv)}; lag values: {sorted(set(r['lag'] for r in mv))[:10]}")
    span=[r['ts1']-r['ts0'] for r in mv]
    from collections import Counter
    print(" timestamp span within a frame:",Counter(span).most_common(6))
    # given counts in coalesced
    print(" given/frame (moving): median",st.median([r['given'] for r in mv]))
    # smoothness: frame-to-frame change in movement relative to magnitude during steady motion
    big=[(a,b) for a,b in zip(mv,mv[1:]) if b['i']==a['i']+1 and abs(a['x'])+abs(a['y'])>40]
    # count 'stalls': moving frame followed by zero frame followed by moving
    stalls=sum(1 for a,b,c in zip(rows,rows[1:],rows[2:]) if a['raw']>4 and b['raw']==0 and c['raw']>4)
    print(f" stalls (moving, empty frame, moving): {stalls}")
