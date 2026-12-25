"""Offline independent sequence comparison and RV32I vs host-command page verification."""
import json,subprocess,sys,csv
from pathlib import Path as P
from PIL import Image
import numpy as np
from reference import simulate,mix,raw
from functools import reduce
def read(p):return json.loads(p.read_text())
def seq(i,n,values):
    if i==0:
        a=list(map(int,values.replace(',',' ').split()));swaps=0
        def digest():return reduce(mix,(v+j*64 for j,v in enumerate(a)),swaps)
        yield digest()
        for tail in range(len(a)-1,0,-1):
            for j in range(tail):
                if a[j]>a[j+1]:
                    a[j],a[j+1]=a[j+1],a[j];swaps+=1
                yield digest()
    elif i==1:
        a,b=0,1
        for k in range(int(values)+1):
            yield reduce(mix,map(int,str(a).zfill(24)),k)
            a,b=b,a+b
    elif i==2:
        h=0;yield h
        for c in b'hello from RV32I C':
            h=mix(h,c);yield h
    else:
        yield None
        for h,_,_,_ in simulate(i,list(map(int,values.split(','))),n):yield h
def rgb444(p):
    x=np.asarray(Image.open(p).convert('RGB'),np.uint16)
    assert not (x%17).any()
    return (x[:,:,0]//17<<8)+(x[:,:,1]//17<<4)+x[:,:,2]//17
def match(root,edges=None,mouse=None):
    pages=[];jobs=[];states={}
    def add(d,name,i,params,speed=1,series=False):
        f=d/(name+'.json');info=read(f);t=info['step'];target='actual_'+name
        states[name]=q=list(seq(i,t+4,params))
        assert q[t]==int(info['hash'],16),(name,t,info['hash'],q[t])
        if series:
            group=d/(name+'_series');rows=read(group/'stream.json');cnt=0
            assert all(not f['crc_errors'] and not f.get('under',0) for f in rows)
            for j,r in enumerate(rows):
                if r['seq']%4!=3:continue
                h=int(r['pc'],16)
                assert h in q,(name,j,h)
                if j<4 or j+4>=len(rows):continue
                l=[a['cursor'] for a in rows[j-4:j] if a['seq']%4 in [1,2]]
                u=[a['cursor'] for a in rows[j+1:j+5] if a['seq']%4 in [1,2]]
                if l and u:
                    lo=max(0,l[-1]-1);hi=u[0]+2
                    if l[-1]<=u[0]:assert h in q[lo:hi],(name,j,l,u,h)
                    else:assert h in q[lo:]+q[:hi],(name,j,l,u,h)
                    cnt+=1
            assert cnt>40
            print('PASS stream',name,cnt)
            info['checked_hashes']=cnt
        if not (d/(name+'_native.png')).exists():return
        paused=int(info['led'],16)%16==1
        jobs.append("out/lab %d '%s' %d %d %d %s && out/emulate out/viz/%s.gpu"%(i,params,t,paused,speed,target,target))
        pages.append((d,name,i,target,info))
    a=P('outputs/arrays.txt').read_text().splitlines()[4]
    for i,(name,v) in enumerate(zip(['sort','fib','hello','fire','water','stars'],[a,'99','','0,5,6','1,2,5','2,96,2'])):
        add(root,name,i,v,2 if i==0 else 1,True)
    if edges:
        for k in (0,1,2,10,24,46,47,99):add(edges,'fib%d'%k,1,str(k))
        add(edges,'sortedCustom',0,'1,-4 7')
        for i,(name,v) in enumerate(zip(['fire','water','stars'],['1,6,7','2,3,6','3,112,3']),3):
            add(edges,name+'Changed',i,v)
    if mouse:
        add(mouse,'sortFinal',0,'3,-2,0,3',2)
        add(mouse,'fibFinal',1,'24',2)
    subprocess.run(['wsl.exe','--exec','bash','-c','set -e\n'+'\n'.join(jobs)],check=True)
    matched=[]
    for d,name,i,target,info in pages:
        actual=rgb444(d/(name+'_native.png'))
        expect=raw(target)
        mask=np.ones((600,800),dtype=bool)
        if i<3:mask[507:521,36:108]=False  # elapsed time varies on physical hardware
        if d==mouse:mask[539:593,77:143]=False # physical pointer last clicked PLAY
        diff=np.count_nonzero((actual!=expect)&mask)
        print(name,'step',info['step'],'tested',mask.sum(),'errors',diff)
        if diff:
            yy,xx=np.nonzero((actual!=expect)&mask)
            raise AssertionError((name,diff,(min(xx),min(yy),max(xx),max(yy))))
        matched.append(dict(**info,source=d.as_posix(),checked=int(mask.sum()),mismatch=int(diff)))
    P('outputs/matches.json').write_text(json.dumps(matched,indent=1))
    print('PASS native pages',len(matched))
if __name__=='__main__':match(*map(P,sys.argv[1:]))
