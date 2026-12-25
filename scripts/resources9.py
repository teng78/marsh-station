"""Count each physical memory primitive once, across Vivado hierarchy changes."""
from pathlib import Path as P
import json, re, sys

def extract(directory):
    def read(name):return (directory/name).read_text(encoding='utf-8',errors='replace')
    groups=dict(boot=['(h13_top)','image_source'],queues='requests results uploads receipts vblanks flips lines pixels characters details'.split(),
                cache=['cache'],core=['cpu'],scan=['display'],graphics=['gfx'],audio=['sound'])
    top={}
    for line in read('hierarchy.rpt').splitlines():
        row=line.split('|')
        if len(row)!=12 or not row[8].strip().isdigit():continue
        n=row[1].strip()
        space=len(row[1])-len(row[1].lstrip())
        r=int(row[8])+int(row[9])/2
        if space==1 and n=='h13_top':total=r
        if (space==3 and n=='(h13_top)') or (space==5 and r):
            assert n not in top
            top[n]=r
    assert sum(top.values())==total
    result={k:sum(top.get(n,0) for n in names) for k,names in groups.items()}
    assert sum(result.values())==total
    utilization=read('util.rpt')
    for k,label in [('bram','Block RAM Tile'),('lut','Slice LUTs'),('ff','Slice Registers'),('dsp','DSPs')]:
        result[k]=float(re.search(r'\| '+label+r'\s*\|\s*([0-9.]+)',utilization)[1])
    assert total==result['bram']
    result.update(free=135-total,primitive_groups=top)
    return result

def compare(tag):
    a=extract(P('outputs/r6'))
    b=extract(P('out')/tag)
    assert a['bram']==132.5 and b['bram']<a['bram']
    return dict(R6=a,R9=b,tiles_freed=a['bram']-b['bram'])

if __name__=='__main__':
    data=compare(sys.argv[1])
    P('outputs/resources9.json').write_text(json.dumps(data,indent=2))
    print('PASS post-route accounting',data['tiles_freed'],'tiles freed')
