"""Digital pose and stress captures with three concurrent live targets."""
from r1_io import *
def poses(w):
    w.wait('start',0,0x340)
    setmode(w,True);game(w,True);click(w)
    status(w,'playing',1,0x1120)
    record(w,'spawn',3150,lambda wait:None)
    az=0
    for a in (0,45,90,179,180,181,270,359,360):
        dest=round(2048*a/360)
        while dest>az:
            n=min(200,dest-az);motion(w,n);az+=n;time.sleep(.025)
        status(w,'yaw%03d'%a,1,0x1120,.19)
    for sgn,label in ((1,'sky'),(-1,'ground')):
        for _ in range(6):
            motion(w,0,sgn*220);time.sleep(.025)
        status(w,label,1,0x1120,.21)
    for n in (200,200,18):motion(w,0,n);time.sleep(.019)
    status(w,'horizon',1,0x1120,.24)
    def spin(wait):
        for i in range(1,97):
            wait(i*35)
            motion(w,64,0,1 if i<93 else 0)
    rows,m=record(w,'three',3550,spin)
    assert m['audio']==30 and m['shots']==30 and m['worst_pix']<1056 and m['gpu_fps']>=29.9
    click(w,4);status(w,'paused',1,test=lambda f:f['led']>>8==18)
    click(w,2);status(w,'cleared',1,4096)
    leave(w,True);setmode(w,False)
    print('PASS 3-target initial condition, pose sweep, 1080 degree spin and held fire')
if __name__=='__main__':
    with connect() as port:
        w=Watch(port,Path(sys.argv[1]));timer=heartbeat(w)
        try:poses(w)
        finally:
            timer.set()
            if w.ok:w.send(52)
