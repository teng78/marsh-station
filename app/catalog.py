"""Expose the six compiled experiment kernels as source files on the board."""
from pathlib import Path as P
import json,re,hashlib
def export():
    root=P('app/desk')
    dest=P('generated/programs')
    dest.mkdir(exist_ok=True,parents=True)
    manifest={}
    defs=[]
    for i,(name,src,fn) in enumerate([('sort','lab_model.h','bubble'),('fib','lab_steps.h','fib_step'),
            ('hello','hello.c','hello'),('fire','lab_model.h','fire_step'),('water','lab_model.h','water_step'),
            ('stars','lab_model.h','starlight')]):
        raw=(root/src).read_text(encoding='utf8')
        start=re.search(r'^.*?\b'+fn+r'\([^;\n]*\)\s*\{',raw,re.M).start()
        part=raw[start:raw.index('\n}',start)+2]+'\n'
        s='// '+name+'.c  |  RV32I  |  '+src+'\n'+part
        assert s.isascii() and len(s)<4096
        f=name+'.c'
        (dest/f).write_bytes(s.encode())
        manifest[f]=dict(source=src,symbol=fn,bytes=len(s),sha256=hashlib.sha256(s.encode()).hexdigest())
        defs.append('static const char source%d[] __attribute__((section(".programs"))) = %s;'%(i,json.dumps(s)))
    defs.append('static const char *const sources[]={'+','.join('source%d'%k for k in range(6))+'};')
    defs.append('static const char *const program_names[]={'+','.join(json.dumps(n) for n in manifest)+'};')
    P('generated/catalog.inc').write_bytes(('\n'.join(defs)+'\n').encode())
    P('generated/catalog.json').write_bytes((json.dumps(manifest,indent=2)+'\n').encode())
    print('Catalog',sum(v['bytes'] for v in manifest.values()),'bytes')
if __name__=='__main__':export()
