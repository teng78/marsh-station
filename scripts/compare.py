from pathlib import Path as P
from PIL import Image, ImageDraw, ImageFont
from preview import rgb
import numpy as np,json
out=P('outputs')
def font(n):return ImageFont.truetype('C:/Windows/Fonts/msyh.ttc',n)
def pair(i,k):
 name=f'anim{i}_{k:03}.gpu.raw'
 return [rgb(P(p)/name).crop((144,88,656,344)) for p in ('out/prev/out/viz','out/viz')]
def header(n):
 im=Image.new('RGB',(1080,72+300*n),'#0c1526')
 d=ImageDraw.Draw(im)
 for x,t in [(18,'R4    /    64 × 32     ·     16 色'),(550,'R5    /    96 × 48     ·     256 级光照')]:
    d.text((x,16),t,font=font(23),fill='#81e4cf')
 return im
sheet=header(3)
stats={}
for i,(name,desc) in enumerate([('Fire','WIND 0    FUEL 5    COOLING 6'),('Water','DAMPING 1    RAIN 2    POWER 5'),('Stars','SPEED 2    COUNT 96    SHIMMER 2')],3):
 frames=[];counts=[]
 for k in range(57,105):
    im=header(1)
    if i==5:
        d=ImageDraw.Draw(im);d.rectangle((0,0,1080,62),fill='#0c1526')
        d.text((18,16),'R4    /    96 颗星',font=font(23),fill='#81e4cf')
        d.text((550,16),'R5    /    96 颗星    ·    16 档光晕',font=font(23),fill='#81e4cf')
    counts.append([])
    for x,p in zip((18,550),pair(i,k)):
        im.paste(p,(x,62))
        counts[-1].append(len(p.getcolors(4096)))
        if k==80:
            sheet.paste(p,(x,62+300*(i-3)))
    line=f'{name}     /     {desc}        ·        Step {k}'
    ImageDraw.Draw(im).text((18,325),line,font=font(18),fill='#d8e0f4')
    frames.append(im)
    if k==80:ImageDraw.Draw(sheet).text((18,325+300*(i-3)),line+('    ·    16 档光晕与半像素定位' if i==5 else ''),font=font(18),fill='#d8e0f4')
 frames[0].save(out/(name.lower()+'.gif'),save_all=True,append_images=frames[1:],duration=[30,30,40]*16,loop=0,disposal=2)
 stats[name]=dict(mean_RGB444=np.array(counts).mean(0).round(2).tolist(),step80=counts[23])
sheet.save(out/'compare.png')
(out/'colors.json').write_text(json.dumps(stats,indent=2))
print(stats)
