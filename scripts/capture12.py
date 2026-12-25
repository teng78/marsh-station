"""Run one live board tour, then check and timestamp the actual USB stream offline."""
from accept12 import run,home,Path,strings,glyphs,time,json,sys,ESC,click,motion,setmode
from nxv8 import replay,crc_ok,packet_size
import re,statistics,hashlib

NAMES=['desktop','intro','cpu','terminal','files','editor','calculator','lab','sort','fib',
       'hello','fire','water','stars','classic','settings','gallery','game','monitor']
DUR=[0,6500,7000,16120,9000,9000,7500,5000,9000,7000,7000,7000,7000,7000,
     11000,9000,12000,16000,12600]
def identify(f,b,t):
    if f['page']>=2:
        if 'LIVE TOUR' in t:
            if 'S2 TERMINAL' in t:return 3
            if 'SYSTEM / CPU' in t:return 2
            if 'C PROGRAMS' in t:return 14
        return 0
    if 'epoch' not in f:return 0
    marker=''.join(c for x,y,c in glyphs(b) if y==574 and x<142)
    m=re.fullmatch(r'(TOUR|LOOP)([01]\d)/18',marker)
    return int(m.group(2)) if m else 0

def text_frame(b):
    assert b[:4]==b'NXV1' and crc_ok(b)
    q=20
    while b[q]:q+=2
    data=b''.join(bytes([c])*n for n,c in zip(b[20:q:2],b[21:q:2]))
    assert len(data)==2400
    return '\n'.join(data[i:i+80].decode('ascii','replace').replace('\0',' ').rstrip() for i in range(0,2400,80))

def capture(w):
    home(w,'before')
    setmode(w,False)
    first=home(w,'start')
    stream=w.path/'stream';stream.mkdir()
    rows=[]
    stage=0
    w.s.reset_input_buffer();w.buf.clear()
    start=time.perf_counter()
    w.tap(44) # This is the only input during the round.
    end=None
    try:
        while True:
            f,b,t=w.get(time.monotonic()+5)
            now=round((time.perf_counter()-start)*1000,3)
            assert now<195000 and f['led'] not in (0xb0f,0x6ff,0x40f,0x50f,0x1fff),f
            mark=identify(f,b,t)
            if mark>stage:
                stage=mark
                print(round(now/1000,2),stage,NAMES[stage],flush=True)
            if not mark and stage and f['page']==0 and 0x340<=f['led']<=0x344:
                if end is None:end=now
            f.update(ms=now,stage=stage if end is None else 0,marker=mark)
            rows.append(f)
            (stream/('%04d.pkt'%len(rows))).write_bytes(b)
            if end and now-end>1300:break
    finally:
        (stream/'stream.json').write_text(json.dumps(rows,indent=1))
    assert stage==18 and w.bad==0
    assert first['reads']==rows[-1]['reads']
def reindex(root):
    # Re-derive chapters from archived packets without changing any payload,
    # timing or recorded status. The upper bits of XY contain rendering flags.
    stream=root/'stream'
    dst=stream/'stream.json'
    rows=json.loads(dst.read_bytes())
    active=0
    for j,f in enumerate(rows,1):
        b=(stream/('%04d.pkt'%j)).read_bytes()
        mark=identify(f,b,text_frame(b) if f['page']>=2 else '')
        if mark:active=mark
        elif active==18 and f['page']==0 and 0x340<=f['led']<=0x344:active=0
        f.update(stage=active,marker=mark)
    assert sorted(set(f['marker'] for f in rows))==list(range(19))
    dst.write_text(json.dumps(rows,indent=1))
def verify(root):
    stream=root/'stream'
    rows=json.loads((stream/'stream.json').read_text())
    count=0;groups={i:[] for i in range(1,19)}
    transitions=[];peak=0;last=-1;digest=hashlib.sha256()
    for j,f in enumerate(rows,1):
        path=stream/('%04d.pkt'%j);b=path.read_bytes()
        digest.update(b)
        assert f['ms']>last and f['crc_errors']==0 and f['flags']&192==192
        last=f['ms']
        assert f['reads']==rows[0]['reads'] and not f.get('under',0),f
        assert f['led'] not in (0xb0f,0x6ff,0x40f,0x50f,0x1fff)
        wire=b
        if 'epoch' in f:
            frame=replay(b);wire=frame['wire']
            assert frame['ops']<=256 and frame['ops']==f['ops']
            peak=max(peak,frame['ops'])
            content=strings(b)
        elif f['page']>=2:content=text_frame(b)
        else:
            assert crc_ok(b)
            content=''
        assert int.from_bytes(wire[8:10],'little')==f['led'] and wire[4]==f['page']
        assert int.from_bytes(wire[16:18],'little')==f['reads'] and wire[18]==f['flags']
        assert identify(f,b,content)==f['marker']
        i=f['marker']
        if i:
            assert f['stage']==i and f['page']==(3 if i in [2,14] else 2 if i==3 else 1 if i==17 else 0)
            if not groups[i]:transitions.append(i)
            groups[i].append((f,content,j))
    assert transitions==list(range(1,19)),transitions
    assert rows[-1]['page']==0 and 0x340<=rows[-1]['led']<=0x344 and not rows[-1]['stage']
    steps=[]
    shots=kills=reloads=0
    for i,rr in groups.items():
        visible=rr[-1][0]['ms']-rr[0][0]['ms']
        assert visible>DUR[i]-1250 and visible<DUR[i]+2500,(i,visible)
        leds={v['led'] for v,c,j in rr}
        text='\n'.join(c for v,c,j in rr)
        if i not in (2,3,14):
            assert re.search('TOUR%02d/18CPU[1-9][0-9]*KIPSDDR[0-9]+MB/SFPS[0-9]+'%i,text),i
        required={1:['MARSH STATION','S2 SHELL'],2:['0000003F','03BC50AC','PASS','128 MiB DDR2'],
          3:['s2> ls /programs','sort.c','fib.c','hello.c','fire.c','water.c','stars.c',
             's2> echo RV32I online > note','s2> cat note\nRV32I online\ns2>'],
          4:['Welcome.txt','/programs','ENTER  /  RUN','stars.c'],5:['Marsh Station','RV32I + DDR2','Welcome to the demo.'],
          6:['4096','00001000'],14:['F(24) = 46368','-9 -4 0 3 7 7 12 19','hello from RV32I C'],
          15:['WALLPAPER','ACCENT'],16:['DDR2 ATLAS'],17:['AUTO PLAY','NORMAL','AIM 100%'],
          18:['112 MIB PROBE OK','1/3  LOAD','2/3  CACHE','3/3  FRAMES']}.get(i,[])
        for token in required:assert token in text,(i,token)
        codes={1:[0xb04],2:[0x501],3:list(range(0xc10,0xc16)),4:[0x950],5:[0x960],6:[0x970],
          7:list(range(0x600,0x607)),8:[0x612],9:[0x622],10:[0x632],11:[0x640],12:[0x650],13:[0x660],
          14:[0x401,0x402,0x403],15:[0x990],16:[0x9a0],17:[0x1000],18:[0x980]}[i]
        assert set(codes)<=leds,(i,leds)
        if i==17:
            shots=max(v['cursor']&2047 for v,c,j in rr if v['seq']%4==1 and v['led']>>8==17)
            kills=max(v['led']&31 for v,c,j in rr if v['led']>>8==17)
            reloads=sum(bool(v['flags']&32 and v['flags']&2) for v,c,j in rr)
            assert shots>=8 and kills>=3 and reloads and any(v['flags']&4 for v,c,j in rr)
        idx=rr[int(.82*len(rr))][2]
        (root/('%02d_%s.pkt'%(i,NAMES[i]))).write_bytes((stream/('%04d.pkt'%idx)).read_bytes())
        steps.append(dict(stage=i,name=NAMES[i],start_ms=rr[0][0]['ms'],visible_ms=round(visible,2),
                          frames=len(rr),sample=idx))
    gaps=[b['ms']-a['ms'] for a,b in zip(rows,rows[1:])]
    result=dict(steps=steps,elapsed_ms=round(next(f['ms'] for f in rows if f['ms']>steps[-1]['start_ms'] and f['stage']==0)-steps[0]['start_ms'],2),
          packets=len(rows),peak_commands=peak,shots=shots,kills=kills,reloading_frames=reloads,crc_errors=0,extra_reads=0,
          aggregate_sha256=digest.hexdigest(),mean_fps=round(1000/statistics.mean(gaps),2),max_gap_ms=round(max(gaps),2))
    (root/'summary.json').write_text(json.dumps(result,indent=2))
    print('PASS 18 live stages', {k:v for k,v in result.items() if k!='steps'})
def interrupt(w):
    a=home(w,'initial')
    setmode(w,False)
    w.tap(75)
    w.wait('loop',0,0xb04)
    w.wait('cpu',3,0x501,'LIVE TOUR')
    w.wait('terminal',2,0xc11,'stars.c')
    w.tap(ESC);home(w,'escTerminal')
    w.tap(44)
    w.wait('once',0,0xb04);w.tap(ESC);home(w,'escDesktop')
    setmode(w,True)
    motion(w,-256,255);time.sleep(.14);motion(w,172,-10);time.sleep(.14);click(w)
    w.wait('mouse',0,0xb04);click(w,2);home(w,'mouseStop')
    setmode(w,False)
    last=home(w,'finished')
    assert not w.bad and a['reads']==last['reads'] and 'LOOP01/18' in strings((w.path/'loop.pkt').read_bytes())
    print('PASS live loop, keyboard cancel in Terminal + desktop, mouse start and cancel')
if __name__=='__main__':
    assert __debug__
    if 'reindex' in sys.argv:
        reindex(Path(sys.argv[1]));verify(Path(sys.argv[1]))
    elif 'verify' in sys.argv:verify(Path(sys.argv[1]))
    elif 'interrupt' in sys.argv:run(sys.argv[1],interrupt)
    else:
        run(sys.argv[1],capture,False)
        verify(Path(sys.argv[1]))
