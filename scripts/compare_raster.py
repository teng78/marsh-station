"""Compare reconstructed R4 pages against R5, allowing only declared HUD locations."""
from pathlib import Path as P
import numpy as np,json,csv
names=[a[0]for a in csv.reader(P('outputs/raster.csv').open())]
def page(file):return np.fromfile(file,'<u2').reshape(600,800)
changes={}
for name in names:
    a=page('out/prev/'+name+'.raw')
    b=page(name+'.raw')
    y,x=np.where(a!=b)
    if len(x):
        changes[P(name).stem]=[int(x.min()),int(y.min()),int(x.max()),int(y.max()),len(x)]
        assert np.all(((636<=x)&(x<786)&(96<=y)&(y<120))|((125<=x)&(x<675)&(427<=y)&(y<494))), (name,changes[P(name).stem])
assert len(names)==802
stats=dict(matched=len(names),identical=len(names)-len(changes),changed=changes)
P('outputs/regression.json').write_text(json.dumps(stats,indent=1))
print('PASS 802 frames outside ACC and READY additions, identical',stats['identical'])
