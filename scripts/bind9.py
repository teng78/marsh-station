"""Bind a preflighted SRAM file to both launch paths. No board access."""
import re,hashlib,json,sys
from pathlib import Path as P
def sha(f):return hashlib.sha256(P(f).read_bytes()).hexdigest()
def render(name,source,tag,ident):
    s,n=re.subn(r'out/r(?:6|9|12)[a-z0-9]+/candidate\.bit','out/'+tag+'/candidate.bit',source)
    assert n==1
    if name.endswith('.ps1'):
        s,n=re.subn(r'(?<=-ne \x27)[0-9a-fA-F]{64}(?=\x27)',ident,s)
        assert n==1 and 'PASS SRAM R12' in s
    else:
        assert 'set mode R12' in s
    return s.encode('ascii')
def bind(tag):
    if not __debug__ or not re.fullmatch('r12[a-z0-9]+',tag):raise SystemExit('Expected a checked R12 build')
    base=P('out')/tag
    report=json.loads((base/'preflight.json').read_bytes())
    ident=sha(base/'candidate.bit')
    assert ident==report['sha256'] and all(report[k]>=0 for k in ('WNS','TNS','WHS','THS','WPWS','TPWS'))
    assert report['pins']==100 and report['simulation_origin']['system']=='full12'
    assert report['simulation_origin']['firmware_sha256']==sha('boot/image.bin')
    cfg=dict(tag=tag,bit=ident,viewer=sha('viewer/NexysView.exe'))
    names=['viewer/Start.ps1','viewer/scripts/program.tcl']
    updates={P(n):render(n,P(n).read_text(),tag,ident) for n in names}
    for p,data in updates.items():p.write_bytes(data)
    P('outputs/build12.json').write_text(json.dumps(cfg,indent=2))
    print('PASS linked SRAM and viewer',cfg)
if __name__=='__main__':bind(sys.argv[1])
