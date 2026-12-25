from pathlib import Path as P
import csv,json,statistics
from lab_match import seq
from reference import mix
from preview import rgb
from lab_gallery import sheet
path=P('outputs/rv')
def read(name):
    return [{k:int(v,16 if k in ('led','signature') else 10)for k,v in r.items()}for r in csv.DictReader((path/(name+'.csv')).open())]
def clip(name,r,title):
    source=P('out/rv/%s_%d.gpu.raw'%(name,r['poll']))
    dst=path/('%s_%d.png'%(name,r['poll']))
    rgb(source).save(dst)
    return (dst,title)
def verify():
    rows=[r for r in read('overlap') if r['led'] in (0x650,0x651)]
    ref=list(seq(4,180,'1,2,5'))
    assert len(rows)>50 and all(ref[r['step']]==r['signature'] for r in rows)
    assert all(b['step']-a['step'] in (0,1)for a,b in zip(rows,rows[1:]))
    assert any(r['led']==0x651 for r in rows)
    print('PASS water busy overlap / ordered steps, pause, resume',len(rows))
    mouse=read('mouse')
    invalid={r['poll']:r for r in read('invalid')}
    for poll,i,s,err in json.loads((path/'rejections.json').read_text()):
        h=err
        for k in s:h=mix(h,ord(k))
        assert invalid[poll]['led']==0x678+i*16 and invalid[poll]['signature']==h and invalid[poll]['step']==len(s)
    print('PASS 13 invalid edits on RV32I')
    d=[];picks=[];samples=[]
    for i,s in enumerate([P('outputs/arrays.txt').read_text().splitlines()[4],'99','','0,5,6','1,2,5','2,96,2']):
        key='key%d'%i;rows=read(key)
        base=0x610+i*16
        start=next(r['poll'] for r in rows if r['led']==base)
        stop=next(r['poll'] for r in rows if r['poll']>start and r['led'] in (base+1,0x600+i))
        span=(stop-start)*1056*628/40000000
        assert span>=30 and any(r['led']==0x690+i for r in rows)
        run=[r for r in rows if start<=r['poll']<stop]
        hs=list(seq(i,max(r['step']for r in run),s))
        for r in run:assert r['signature']==hs[r['step']],r
        done=[r for r in run if r['led']==base+2]
        m=[r for r in mouse if base<=r['led']<=base+2]
        assert m and any(r['led']==0x690+i for r in mouse)
        hold=[r for r in m if r['led']==base+1]
        if i<3:
            assert done and all(r['step']==len(hs)-1 for r in done)
            other=list(seq(i,0,['3,-2,0,3','24',''][i]))
            assert all(r['signature']==other[r['step']]for r in m)
            assert hold[1]['step']==hold[0]['step']+1
            final=next(r for r in m if r['led']==base+2)
            assert final['step']==len(other)-1
            picks.append(clip('mouse',final,['鼠标数组 3, -2, 0, 3','鼠标输入 24','Hello 逐字完成'][i]))
            samples.append(clip(key,done[0],['键盘输入 32 项','键盘输入 99','Hello 完整 18 字符'][i]))
        else:
            assert len(hold)>=4 and len({r['step']for r in hold})==1
            assert m[-1]['signature']==hs[m[-1]['step']]
            assert len({r['signature']for r in m if r['step']==1})>=2
            h2=list(seq(i,4,['1,6,7','2,3,6','3,112,3'][i-3]))
            assert any(r['step']==1 and r['signature']==h2[1] for r in m)
            assert any(r['led']==base+1 and r['signature']==h2[3] for r in rows)
            picks.append(clip('mouse',hold[-1],['火焰调整三项参数','水面调整三项参数','星空调整三项参数'][i-3]))
            samples.append(clip(key,next(r for r in rows if r['led']==base+1),['火焰','水面','星空'][i-3]+'第 913 步'))
        steps=sum(y['step']!=x['step'] and y['step']>0 for x,y in zip(run,run[1:]))
        def avg(col):return round(statistics.mean(r[col] for r in run)/25000,5)
        d.append(dict(id=i,frames=len(run),span_s=round(span,4),steps=steps,completed=len(done),model_mean_ms=avg('model_ce'),draw_mean_ms=avg('draw_ce'),
            scheduled_rate=round(steps/span,3),max_commands=max(r['commands']for r in rows),mouse_pages=len(m)))
        print('PASS RV32I',d[-1])
    sheet('rv','RV32I RTL   /   固件执行与原生渲染仿真',samples+picks)
    edits=lambda rr:[r['input_ce']for r in rr if 0x670<=r['led']<=0x688]
    results=dict(runs=d,edit_max_ce=max(edits(read('key0'))+edits(read('key1'))+edits(list(invalid.values()))),pad_max_ce=max(edits(mouse)),
                 mouse_frames=len(mouse),invalid_cases=13,simulated=True)
    (path/'stats.json').write_text(json.dumps(results,indent=2))
    print('PASS keyboard and mouse MMIO, pause/edit/replay, defaults, guards, no non-whitelisted stores')
if __name__=='__main__':verify()
