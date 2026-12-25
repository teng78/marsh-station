from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
from preview import rgb
import sys,json,hashlib,csv
root=Path('outputs');viz=root/'viz';viz.mkdir(exist_ok=True)
def sheet(name,title,items,cols=3):
    rows=(len(items)+cols-1)//cols
    im=Image.new('RGB',(28+cols*416,92+rows*344),'#0c1526')
    d=ImageDraw.Draw(im)
    font=lambda size:ImageFont.truetype('C:/Windows/Fonts/msyh.ttc',size)
    d.text((22,17),title,fill='#82ead2',font=font(28))
    for j,(path,label) in enumerate(items):
        x=22+416*(j%cols);y=73+344*(j//cols)
        with Image.open(path) as f:im.paste(f.convert('RGB').resize((400,300),Image.Resampling.LANCZOS),(x,y))
        d.text((x,y+304),label,font=font(18),fill='#ebeff9')
    im.save(root/(name+'.png'))
def frames():
    hashes={}
    for item in csv.reader((root/'viz.csv').open()):
        p=Path(item[0]);raw=Path(item[0]+'.raw')
        hashes[p.stem]=hashlib.sha256(raw.read_bytes()).hexdigest()
        rgb(raw).save(viz/(p.stem+'.png'),compress_level=2)
    assert len(hashes)==1574
    (root/'pixels.json').write_text(json.dumps(hashes,indent=1))
    sheet('hello','HELLO    /    C 逐字符输出，含 3 个空格',[(viz/('hello%02d.png'%i),'已输出 %d / 18'%i) for i in [0,1,5,6,10,11,16,17,18]])
    pics=[Image.open(viz/('hello%02d.png'%i)) for i in range(19)]
    pics[0].save(root/'hello.gif',save_all=True,append_images=pics[1:],duration=[600]+[220]*17+[2000],loop=0,disposal=2)
    sheet('fib','FIBONACCI    /    十进制递推与进位',[(viz/('fib%d_%02d.png'%(i,i)),'n = %d'%i) for i in (0,1,2,10,24,46,47,99)]+[(viz/'err1_8.png','越界输入保留在编辑页')])
    sheet('edit','INPUT    /    共用编辑器和校验器',[(viz/(n+'.png'),s) for n,s in [('edit0','选中原输入'),('edit1','目标项'),('maxedit','159 字符'),('err0_2','负号缺少数值'),('err0_4','空元素'),('err0_6','超过 32 个数'),('err0_7','整数越界'),('err0_9','缓冲已满'),('err1_3','非法字符')]])
    sheet('idle','LAB    /    待机预览',[(viz/('idle%d.png'%i),n) for i,n in enumerate(['排序','递推','逐字输出','火焰','水面','星空'])])
    cases=json.loads((root/'sort.json').read_text())
    picks=[]
    for i,n in enumerate(['已排序','逆序','重复','正负混合','32 项混合','32 项全相等']):
        t=cases[i]['comparisons']
        for k in [0,t//2,t]:picks.append((viz/('sort%d_%03d.png'%(i,k)),'%s    /    %d 次比较'%(n,k)))
    sheet('sort','SORT LAB    /    原始输入、中间状态与结果',picks)
    r=json.loads((root/'reference.json').read_text())
    for i,n in enumerate(['Fire','Water','Stars']):
        sheet(n.lower(),n+'    /    同一初态的第 80 步',[(viz/(d['id']+'.png'),d['parameter']+'    '+str(d['value'])) for d in r[i*9:i*9+9]])
    print('PASS',len(hashes),'RGB444 frames')
if __name__=='__main__':frames()
