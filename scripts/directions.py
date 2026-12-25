"""Live R5d check. Read the actual last input snapshot in READY, without aiming or firing."""
import json,sys,queue,time,threading,traceback
from pathlib import Path
from r1_io import connect,Watch,heartbeat,setmode,game,leave
from game_monitor import signed10

steps=[
    ('off','先拨下 SW2',0,0,0),
    ('neutral','拿平，拨起 SW2 后稳住',2,0,0),
    ('front','前倾   ↓   压低远端',2,0,-1),
    ('back','后倾   ↑   压低开关这边',2,0,1),
    ('left','左倾   ←   压低左边',2,-1,0),
    ('right','右倾   →   压低右边',2,1,0),
    ('center','回到最初的姿势',2,0,0),
]
def matches(i,state,yaw,pitch):
    _,_,s,h,v=steps[i]
    if s!=state or max(abs(yaw),abs(pitch))>192:return False
    if not (h or v):return yaw==pitch==0
    return h*yaw+v*pitch>=20 and abs(h*pitch-v*yaw)<=15

def run(dest,events,stop):
    def show(*args):events.put(args)
    try:
        with connect() as port:
            w=Watch(port,dest/'packets')
            t=heartbeat(w)
            entered=False
            try:
                w.wait('start',0,0x340,secs=4)
                setmode(w,False)
                game(w,False)
                entered=True
                w.send(56,137)  # CPU's last 0x300068 snapshot, read-only diagnostic
                skip=3
                index=good=0
                rows=[]
                accepted={}
                begin=time.monotonic()
                change=begin
                while index<len(steps) and not stop.is_set():
                    f,pkt,_=w.get(time.monotonic()+2)
                    assert f['page']==1 and f['led']==0x1000
                    if f['seq']%4!=3:continue
                    if skip:skip-=1;continue
                    bits=int(f['pc'],16)
                    assert bits&0xc00000c0==0
                    state=(bits>>8)&3
                    x,y=signed10(bits>>10),signed10(bits>>20)
                    now=time.monotonic()
                    key,label,*_=steps[index]
                    (w.path/('%04d.pkt'%len(rows))).write_bytes(pkt)
                    rows.append([round(now-begin,3),key,state,x,y])
                    if now-change>36 or now-begin>130:raise TimeoutError(key)
                    good=good+1 if now-change>=.55 and matches(index,state,x,y) else 0
                    show(index,label,state,x,y,good)
                    if good>=3:
                        accepted[key]=len(rows)-1
                        change=now;good=0;index+=1
                    (dest/'check.json').write_text(json.dumps(dict(rows=rows,accepted=accepted,crc=w.bad),indent=1))
            finally:
                if w.ok:w.send(56,0)
                try:
                    if entered:leave(w,False)
                finally:
                    t.set()
                    if w.ok:w.send(52)
        if stop.is_set():return
        assert len(accepted)==len(steps) and not w.bad
        (dest/'pass.txt').write_text('PASS real board CPU snapshots / off, neutral, down, up, left, right, center / CRC 0')
        show('done','四向通过，回正停转','可以放下板子了')
    except Exception:
        (dest/'error.txt').write_text(traceback.format_exc(),encoding='utf8')
        show('done','本次核对未完成','已保存记录')

def main():
    import tkinter as tk
    dest=Path(sys.argv[1])
    dest.mkdir(exist_ok=False)
    events=queue.Queue()
    stop=threading.Event()
    bg='#0d1a2c'
    teal='#70ecca'
    sky='#a8caeb'
    win=tk.Tk()
    win.title('REED RUN   ·   R5d 实板方向核对')
    win.configure(bg=bg)
    win.geometry('620x365')
    win.attributes('-topmost',True)
    def text(s,size,c):
        o=tk.Label(win,text=s,fg=c,bg=bg,font=('Microsoft YaHei',size,'bold'))
        o.pack(pady=10);return o
    header=text('REED RUN     /     R5d     /     实板方向核对',12,sky)
    title=text('板面向上，开关朝自己',22,teal)
    info=text('按提示轻轻倾斜，保持到下一步',14,'white')
    gauge=tk.Canvas(win,bg=bg,width=550,height=64,highlightthickness=0)
    gauge.pack(pady=3)
    tip=text('先点开始，只操作 SW2 和板子',11,sky)
    def start():
        button.destroy()
        win.unbind('<Return>')
        win.after_cancel(timeout)
        tip.config(text='不需要按板载按钮')
        title.config(text='正在进入 READY…')
        threading.Thread(target=run,args=(dest,events,stop),daemon=True).start()
    button=tk.Button(win,text='   开 始   ',command=start,font=('Microsoft YaHei',14,'bold'),bg=teal,fg=bg)
    button.pack()
    win.bind('<Return>',lambda e:start())
    timeout=win.after(120000,win.destroy)
    def close():
        stop.set()
        win.after(1400,win.destroy)
    win.protocol('WM_DELETE_WINDOW',close)
    def update():
        while not events.empty():
            item=events.get()
            gauge.delete('all')
            if item[0]=='done':
                title.config(text=item[1]);info.config(text=item[2]);tip.config(text='')
                win.after(2400,win.destroy);return
            i,label,state,h,v,good=item
            title.config(text=label)
            header.config(text='REED RUN    /    R5d     ·     %d / 7     ·     ACC %s'%(i+1,['OFF','CAL','ON','ERR'][state]))
            parts=[]
            if h:parts.append('向右' if h>0 else '向左')
            if v:parts.append('抬头' if v>0 else '低头')
            info.config(text='实板视角指令     '+('   '.join(parts) or '停止'))
            for j,(a,b,value) in enumerate([('左','右',h),('下','上',v)]):
                y=15+j*33
                gauge.create_line(55,y,495,y,fill='#28405a',width=9)
                gauge.create_line(275,y,275+value,y,fill=teal if not j else '#ffc373',width=9)
                gauge.create_line(275,y-8,275,y+8,fill='white',width=2)
                for x,name in ((26,a),(524,b)):
                    gauge.create_text(x,y,text=name,font=('Microsoft YaHei',11),fill=sky)
            tip.config(text='稳住，等待下一步' if good else '稍微调整姿势，动作尽量轻')
        win.after(50,update)
    update()
    win.mainloop()
if __name__=='__main__':main()
