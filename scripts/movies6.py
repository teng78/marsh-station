from pathlib import Path as P
from PIL import Image
from preview import rgb
import subprocess,json
def encode(name,frames,w,h,n):
    proc=subprocess.Popen(['ffmpeg','-loglevel','error','-nostdin','-y','-f','rawvideo','-pix_fmt','rgb24','-s',f'{w}x{h}','-r','30','-i','pipe:0','-c:v','libx264','-threads','2','-crf','13','-pix_fmt','yuv420p','-movflags','+faststart','outputs/'+name+'.mp4'],stdin=subprocess.PIPE)
    for frame in frames:
        assert frame.size==(w,h)
        proc.stdin.write(frame.convert('RGB').tobytes())
    proc.stdin.close()
    assert proc.wait()==0
    v=json.loads(subprocess.check_output(['ffprobe','-loglevel','error','-select_streams','v:0','-show_entries','stream=width,height,nb_frames','-of','json','outputs/'+name+'.mp4']))['streams'][0]
    assert (v['width'],v['height'],int(v['nb_frames']))==(w,h,n)
    print('PASS',name,w,h,n)
def animations():
    files=[P('out/viz/anim%d_%03d.gpu.raw'%(k,i))for k in [3,4,5]for i in range(57,105)]
    encode('fields',(rgb(p)for p in files),800,600,144)
    for k in (4,5):
        images=[rgb(f)for f in files if 'anim%d_'%k in f.name]
        images[0].save('outputs/'+('water' if k==4 else 'stars')+'.gif',save_all=True,append_images=images[1:],duration=[30,30,40]*16,loop=0,disposal=2)
    def graphs():
        for prefix,n in [('auto',121),('loss',205),('win',205)]:
            for j in range(n):yield Image.open('outputs/native/%s%03d.png'%(prefix,j))
    encode('game',graphs(),800,600,531)
    with Image.open('outputs/fire6.gif')as im:
        def fire():
            for i in range(48):im.seek(i);yield im
        encode('fire6',fire(),1072,348,48)
if __name__=='__main__':animations()
