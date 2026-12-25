"""USB PC test mode only, after validated SRAM program and a stable desktop."""
from pathlib import Path as P
import sys,subprocess,time,json
from wire6 import split
stages={
 'tools':['workbench9'],
 'pointer':['pointer9'],
 'accelerometer':['sensor_board'],
 'viewer':['--check'],
 'pause':['native_capture'],
 'loss':['end6','start'],
 'commands':['commands'],
 'keys':['r1_io','0'],
 'mouse':['r1_io','1'],
 'windows':['Win9'],
 'labs':['lab_board','3','4','5','0','1','2'],
 'input':['lab_edges'],
 'pad':['lab_mouse'],
 'negative':['end6','start','miss'],
 'motion':['motion9'],
}
def run(dest,key,attempt):
    folder=dest/(key+str(attempt))
    assert not folder.exists()
    log=folder.with_suffix('.log');assert not log.exists()
    name,*args=stages[key]
    if name=='Win9':
        cmd=['out/Win9.exe',str(folder)]
    elif name=='--check':
        cmd=['viewer/NexysView.exe',name,str(folder)]
    else:
        cmd=[sys.executable,'-X','utf8','-u','-B','scripts/'+name+'.py',str(folder),*args]
    print('BEGIN',folder,flush=True)
    with log.open('xb')as f:
        res=subprocess.run(cmd,stdout=f,stderr=subprocess.STDOUT,creationflags=0x08000000)
    if name=='--check':
        log.write_bytes((folder/'uart.txt').read_bytes())
    if res.returncode:
        print(log.read_text(encoding='utf8',errors='replace')[-560:],flush=True)
        raise SystemExit(res.returncode)
    pkts=list(folder.rglob('*.pkt'))
    assert pkts and 'PASS' in log.read_text(encoding='utf-8-sig')
    for p in pkts:split(p.read_bytes())
    print('PASS',key,len(pkts),'packets',flush=True)
    time.sleep(.5)
if __name__=='__main__':
    assert __debug__
    dest=P(sys.argv[1]);assert (dest/'preflight.json').exists()
    for stage in sys.argv[3:] or list(stages):
        run(dest,stage,int(sys.argv[2]))
