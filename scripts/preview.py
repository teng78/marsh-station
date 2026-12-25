from pathlib import Path
from PIL import Image
import numpy as np
def rgb(f):
    p=np.fromfile(f,'<u2').reshape(600,800)
    assert np.max(p)<=4095
    return Image.fromarray(np.stack([((p>>n)&15)*17 for n in [8,4,0]],axis=2).astype('uint8'))
if __name__=='__main__':
    for f in Path('out/reference').glob('*.raw'):
        p=Path('outputs/native')/f.name.replace('.gpu.raw','.png')
        p.parent.mkdir(exist_ok=True,parents=True)
        rgb(f).save(p)
