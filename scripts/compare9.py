from pathlib import Path as P
import csv,json,hashlib
def data(p):
    return {P(k).name:(k,int(n),int(tex),int(w),int(t)) for k,n,tex,w,t in csv.reader(P(p).read_text().splitlines())}
base=P('../exp26_r6')
src=data(base/'out/raster6.txt')
dst=data('out/oracle9.csv')
assert len(src)==2404 and src.keys()<=dst.keys()
for k in dst.keys()-src.keys():
    assert k.startswith('actual_') and (base/'out/viz'/(k+'.raw')).read_bytes()==P(dst[k][0]+'.raw').read_bytes()
items=[]
for k,(f,n,tex,w,t) in sorted(src.items()):
    g,nn,r,ww,tt=dst[k]
    assert n==nn and w==ww==960000
    orig=(base/(f+'.raw')).read_bytes()
    assert len(orig)==w and orig==P(g+'.raw').read_bytes(),k
    assert (base/(f+'.meta')).read_bytes()==P(g+'.meta').read_bytes(),k
    items.append([k,n,tex,r,t,tt,hashlib.sha256(orig).hexdigest()])
with open("outputs/identical9.csv","w",newline="") as f:
    wr=csv.writer(f);wr.writerow(['name','ops','before_bytes','after_bytes','before_ticks','after_ticks','sha256']);wr.writerows(items)
summary=dict(frames=len(items),identical_pixels=len(items)*480000,texture_R6=sum(row[2] for row in items),texture_R9=sum(row[3] for row in items),ticks_R6=sum(row[4] for row in items),ticks_R9=sum(row[5] for row in items))
P('outputs/compare9.json').write_text(json.dumps(summary,indent=2))
print(summary)
