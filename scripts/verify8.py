"""Audit saved board traffic. Compare every RGB444 pixel against independent F10 reads."""
import argparse,json,subprocess,tempfile,re
from pathlib import Path
import numpy as np
from PIL import Image
from nxv8 import replay
from wire6 import split,sample8

ROOT=Path(__file__).resolve().parents[1]
def render_many(files,target):
    target.mkdir(exist_ok=True,parents=True)
    for name,p in files.items():(target/(name+'.pkt')).write_bytes(p.read_bytes())
    subprocess.run([str(ROOT/'viewer/NexysView.exe'),'--native',str(target.resolve())],check=True)

def pixels(p):
    with Image.open(p) as img:
        assert img.size==(800,600)
        rgb=np.asarray(img.convert('RGB')).astype('u2')
    assert not np.any(rgb%17)
    return (rgb[:,:,0]//17)*256+(rgb[:,:,1]//17)*16+rgb[:,:,2]//17

def bands(folder):
    raw=bytearray()
    for i in range(1,51):
        packet=(folder/('%02d.pkt'%i)).read_bytes()
        assert packet[:4]==b'NXV1' and packet[4]<2
        assert int.from_bytes(packet[12:16],'little')==0xfe820000+i
        piece,side=split(packet)
        assert len(piece)==19200 and not side
        raw+=piece
    data=np.frombuffer(raw,'u1').astype('u2').reshape(2,600,800)
    assert data[1].max()<16
    return data[0]+256*data[1]

def audit_series(folder):
    rows=json.loads((folder/'stream.json').read_bytes())
    files=sorted(folder.glob('*.pkt'))
    assert len(files)==len(rows)>2
    frames=[];saved=0;full=0;actual=0;keys=0;updated=0;gaps=0;changes=0
    for p,r in zip(files,rows):
        f=replay(p.read_bytes())
        assert f['seq']==r['seq'] and f['epoch']==r['epoch'] and r['bytes']==len(f['wire'])
        assert not r['crc_errors'] and f['ops']==r['ops'] and f['key']==r['key']
        if frames:
            prev=frames[-1]
            step=(f['epoch']-prev['epoch'])&2047
            assert 0<((f['seq']-prev['seq'])&255)<128 and step<1024
            if not step:assert f['visual']==prev['visual']
            updated+=int(step!=0)
            gaps+=((f['seq']-prev['seq'])&255)-1
            changes+=int(f['visual']!=prev['visual'])
        length=110+len(f['commands'])+len(f['surface'])
        assert len(f['wire'])<=length
        full+=length;actual+=len(f['wire']);saved+=length-len(f['wire']);keys+=f['key']
        frames.append(f)
    sec=(rows[-1]['ms']-rows[0]['ms'])/1000
    dt=np.diff([r['ms'] for r in rows])
    assert np.min(dt)>=0 and sec>0
    return dict(packets=len(rows),keys=keys,seconds=round(sec,3),sequence_missing=gaps,
        p95_ms=round(float(np.percentile(dt,95)),3),max_ms=round(float(dt.max()),3),
        changed_inputs_hz=round(changes/sec,2),
        uart_fps=round((len(rows)-1)/sec,2),fresh_epoch_hz=round(updated/sec,2),
        average_B=round(actual/len(rows),2),peak_B=max(r['bytes'] for r in rows),
        no_delta_B=full,wire_B=actual,delta_saved_B=saved,savings_percent=round(100*saved/full,2),
        line_utilization_percent=round((actual-rows[0]['bytes'])/sec/2000,2),crc_errors=0)

def audit(base,target,minimum_fps=0,runs=None):
    assert __debug__ and base.is_dir()
    target.mkdir(exist_ok=True,parents=True)
    records=0;legacy=0;stills={};series={}
    roots=[base]
    if runs:
        roots=[]
        for r in sorted(set(json.loads(runs.read_bytes()).values())):
            assert re.fullmatch('[a-zA-Z0-9_]+',r)
            roots.append(base/r)
            if re.fullmatch('test[0-9]+',r):roots.append(base/(r+'_boot'))
        assert roots and all(d.is_dir() for d in roots)
    def selected(pattern):return sorted(p for root in roots for p in root.rglob(pattern))
    f7={}
    for p in selected('gallery_raw.bin'):
        data,tail=split(p.read_bytes())
        assert not tail and len(data)==19200 and p.read_bytes()[:4]==b'NXV1'
        assert data==sample8((p.parent/'gallery_after.pkt').read_bytes())
        f7[str(p.relative_to(base))]=len(data)
        print('PASS F7',p,len(data))
    for p in selected('*.pkt'):
        packet=p.read_bytes()
        if packet.startswith(b'NXV3'):
            replay(packet);records+=1
        else:split(packet);legacy+=1
    for path in selected('stream.json'):
        folder=path.parent
        if not next(folder.glob('*.pkt'),None):continue
        desc=audit_series(folder)
        series[str(folder.relative_to(base))]=desc
        print('stream',folder,desc,flush=True)
        assert desc['uart_fps']>=minimum_fps,(folder,"UART frame rate",desc)
    for p in selected('01.pkt'):
        d=p.parent
        b=p.read_bytes()
        if b[:4]!=b'NXV1' or int.from_bytes(b[12:16],'little')!=0xfe820001:continue
        # The exact archive names used by native_capture.py, end6.py and lab_board.py.
        candidates=['after'] if d.name in ('original','live','repeat') else []
        if d.name.endswith('_native'):candidates.extend([d.name[:-7]+'_after',d.name[:-7]])
        candidates.extend([d.name,d.name+'_after','after'])
        source=next((d.parent/(n+'.pkt') for n in candidates if (d.parent/(n+'.pkt')).is_file()),None)
        assert source is not None,(d,'missing matching NXV3 archive')
        key='-'.join(d.relative_to(base).parts)
        stills[key]=(d,source)
    comparison={}
    if stills:
        with tempfile.TemporaryDirectory() as scratch:
            tmp=Path(scratch)
            render_many({k:p for k,(d,p) in stills.items()},tmp)
            for key,(d,source) in stills.items():
                png=tmp/(key+'.native.png');observed=pixels(png);expected=bands(d)
                bad=int(np.count_nonzero(expected!=observed))
                assert bad==0,(d,source,'divergent RGB444 pixels',bad)
                comparison[key]=dict(bands=str(d.relative_to(base)),preview=str(source.relative_to(base)),
                    pixels=480000,wrong=bad)
                (target/png.name).write_bytes(png.read_bytes())
                (target/(key+'.pkt')).write_bytes(source.read_bytes())
                print('PASS F10 image',key,'480000 pixels',flush=True)
    assert records>0
    windows={}
    for log in selected('results.csv'):
        if not log.parent.name.startswith('windows'):continue
        with tempfile.TemporaryDirectory() as scratch:
            tmp=Path(scratch)
            cases={p.stem:p for p in log.parent.glob('*.pkt')}
            assert set(cases)=={'desktop','monitor','fire','turn','water'}
            render_many(cases,tmp)
            for name,p in cases.items():
                with Image.open(p.with_suffix('.png')) as im:
                    assert im.size==(832,710)
                    direct=np.asarray(im.convert('RGB'))[51:651,16:816]
                with Image.open(tmp/(name+'.native.png')) as im:
                    assert im.size==(800,600)
                    assert np.array_equal(np.asarray(im.convert('RGB')),direct),name
                windows[name]=480000
        print('PASS actual GDI content matches native reconstruction',len(windows))
    result=dict(windows=windows,f7=f7,nxv3=records,nxv1_or_nxv2=legacy,streams=series,full_frame_comparison=comparison)
    (target/'summary.json').write_text(json.dumps(result,indent=2))
    print('PASS board packet replay',records,'native',legacy,'legacy or bands',len(comparison),'full frames')
    return result

if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('folder',type=Path)
    ap.add_argument('--out',type=Path,default=ROOT/'outputs/live8')
    ap.add_argument('--minimum-fps',type=float,default=0)
    ap.add_argument('--runs',type=Path)
    args=ap.parse_args()
    audit(args.folder,args.out,args.minimum_fps,args.runs)
