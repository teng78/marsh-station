"""Guided direction capture via read-only NXV1 diagnostic slots."""
from sensor_board import *
import tkinter as tk
import queue,traceback
dest=Path(sys.argv[1])
dest.mkdir(exist_ok=False)
steps=[('level','拿平，开关朝自己'),('front','前倾  ↓  压低远离身体的边'),('back','后倾  ↑  压低靠近身体的边'),('left','左倾  ←  压低左边'),('right','右倾  →  压低右边'),('center','回到最初的姿势')]
q=queue.Queue()
stop=threading.Event()
def run():
 try:
    with connect() as port:
        w=Watch(port,dest/'raw')
        w.get(time.monotonic()+3)
        t=heartbeat(w)
        try:
            time.sleep(.4)
            for attempt in range(3):
                if read(w,0,2)[-1]==0xa5ad1df2:break
            else:raise RuntimeError('sensor ID not found')
            w.send(56,130)
            rows={}
            for key,title in steps:
                start=time.monotonic()
                vals=[]
                q.put((title,'换到这个姿势，稳住不动',0))
                while time.monotonic()-start<3.6:
                    if stop.is_set():return
                    f,b,_=w.get(time.monotonic()+2)
                    dt=time.monotonic()-start
                    q.put((title,'保持住   %.1f 秒'%max(0,3.6-dt),dt/3.6))
                    if f['seq']%4!=3:continue
                    v=pair(int(f['pc'],16))
                    (w.path/('%s_%03d.pkt'%(key,len(vals)))).write_bytes(b)
                    vals.append([round(dt,3),*v])
                s=[v[1:] for v in vals if v[0]>1.8]
                assert len(s)>=3
                rows[key]=dict(raw=vals,median=[statistics.median(c) for c in zip(*s)])
                (dest/'axes.json').write_text(json.dumps(dict(rows=rows,crc=w.bad),indent=2))
        finally:
            t.set()
            if w.ok:w.send(56,0)
    q.put(('采集完成，可以放下板子了','窗口即将自动关闭',2))
 except Exception:
    (dest/'error.txt').write_text(traceback.format_exc(),encoding='utf8')
    q.put(('采集未完成','未读到有效数据，请查看采集日志',2))
def start():
    btn.destroy()
    window.unbind('<Return>')
    window.after_cancel(timeout)
    a.config(text='正在连接板子…')
    threading.Thread(target=run,daemon=True).start()
def refresh():
    while not q.empty():
        title,sub,p=q.get()
        a.config(text=title)
        b.config(text=sub)
        bar.coords(fill,0,0,int(530*min(1,p)),6)
        if p==2:window.after(3000,window.destroy)
    window.after(50,refresh)
def close():
    stop.set()
    window.after(500,window.destroy)
bg='#0c1b2b'
window=tk.Tk()
window.title('REED RUN   ·   四向校准')
window.configure(bg=bg)
window.geometry('620x310')
window.attributes('-topmost',True)
window.protocol('WM_DELETE_WINDOW',close)
def label(text,size,color):
    line=tk.Label(window,text=text,bg=bg,fg=color,font=('Microsoft YaHei',size,'bold'))
    line.pack(pady=9)
    return line
label('REED RUN    /    四向校准    ·    约 22 秒',12,'#8dadd0')
a=label('板面向上，开关朝自己',21,'#77f1d2')
b=label('跟随提示倾斜约 15°，每次保持到下一条提示',13,'white')
bar=tk.Canvas(window,bg='#233a52',width=530,height=6,highlightthickness=0)
bar.pack(pady=12)
fill=bar.create_rectangle(0,0,0,6,fill='#77f1d2',outline='')
btn=tk.Button(window,text='   开 始   ',command=start,font=('Microsoft YaHei',14,'bold'),bg='#77f1d2',fg=bg)
btn.pack(pady=7)
window.bind('<Return>',lambda e:start())
timeout=window.after(300000,window.destroy)
refresh()
window.mainloop()
