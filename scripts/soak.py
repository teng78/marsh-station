from r1_io import *
def soak(w,seconds):
    start=w.wait("start",0,0x340)
    setmode(w,False)
    rows=[];t=time.monotonic()
    while time.monotonic()-t<seconds:
        f,q,_=w.get(time.monotonic()+2)
        assert f['page']==0 and f['led']==832 and f['reads']==start['reads'] and f['flags']==192 and f['status']&8
        if len(rows)%250==0:(w.path/('%05d.pkt'%len(rows))).write_bytes(q)
        f.update(elapsed=time.monotonic()-t);rows.append(f)
    (w.path/'frames.json').write_text(json.dumps(rows))
    a=[f for f in rows if 'vga' in f]
    d=(a[-1]['vga']-a[0]['vga'])%65536;k=(a[-1]['flips']-a[0]['flips'])%65536
    fps=k*40e6/(1056*628*d)
    m=dict(seconds=rows[-1]['elapsed'],uart=len(rows),unique=len({r['sha'] for r in rows}),vga=d,flips=k,fps=fps,
      peak=max(f.get('peak',0) for f in rows),line=max(f['cursor'] for f in rows if f['seq']%4 in (0,3)),bad=w.bad)
    (w.path/'soak.json').write_text(json.dumps(m,indent=2))
    assert not w.bad and fps>=29.9 and 0<m['line']<1056 and m['unique']>100
    print('PASS desktop repeated',m)
if __name__=='__main__':
    with connect() as port:soak(Watch(port,Path(sys.argv[1])),float(sys.argv[2]))
