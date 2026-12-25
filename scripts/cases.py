from pathlib import Path
from random import Random
r=Random(2404)
cases=[[1,2,3,5,8,13,21,34],list(range(9,0,-1)),[5,2,5,2,0,5,0,2],[12,-4,7,0,19,7,-9,3],[-999,999,0]+r.sample(range(-998,999),29),[-999]*32,[999,-999],[7,7]]
cases.extend([[r.randint(-999,999) for _ in range(r.randint(2,32))] for _ in range(128)])
Path('outputs/arrays.txt').write_text(''.join((',' if i%2 else ' ').join(map(str,a))+'\n' for i,a in enumerate(cases)))
