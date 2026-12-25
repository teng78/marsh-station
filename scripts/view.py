"""Nexys View NXV1/2/3 digital path. Never sends a key before verifying the board packet."""
from pathlib import Path
from nxv8 import packet_size,crc_ok,decode
import threading
import time,json,hashlib,struct
class Watch:
    def __init__(self,s,dst):
        self.lock=threading.Lock();self.s=s;self.path=dst;self.marks=[];self.ok=False;self.buf=bytearray();self.bad=0
        self.path.mkdir(exist_ok=False);self.seed=None;self.awaiting=0
    def get(self,end):
        while time.monotonic()<end:
            # Parse queued frames before blocking on the next FTDI delivery.
            b=self.buf
            i=min((x for x in (b.find(b'NXV1'),b.find(b'NXV2'),b.find(b'NXV3')) if x>=0),default=-1)
            if i<0:del b[:-3]
            else:del b[:i]
            try:length=packet_size(b)
            except ValueError:self.bad+=1;del b[0];continue
            if not length or len(b)<length:
                size=self.s.in_waiting
                if not size:time.sleep(.001);continue
                b.extend(self.s.read(min(16384,size)))
                continue
            wire=bytes(b[:length])
            if not crc_ok(wire):
                (self.path/('crc%d.bin'%self.bad)).write_bytes(wire)
                self.bad+=1;del b[0];continue
            del b[:length]
            if wire[3]==51:
                try:frame=decode(wire,self.seed)
                except LookupError:self.awaiting+=1;continue
                if frame['key']:self.seed=frame
                data=frame['visual']
            else:
                self.seed=None
                stop=20
                while wire[stop]:stop+=2
                data=b''.join(bytes([c])*n for n,c in zip(wire[20:stop:2],wire[21:stop:2]))
            page,dim,cursor,led,seq,status,pc,reads,flags,version=struct.unpack('<BBHHBBIHBB',wire[4:20])
            assert version==72 and page<=3 and dim<=16
            assert wire[3]==51 or len(data)==(2400 if page>=2 else 19200)
            self.ok=True
            info=dict(page=page,dim=dim,cursor=cursor,led=led,seq=seq,status=status,pc=hex(pc),reads=reads,
                flags=flags,sha=hashlib.sha256(data).hexdigest(),crc_errors=self.bad)
            if wire[3]==51:
                info.update(epoch=frame['epoch'],ops=frame['ops'],side=frame['ops']*16,
                    bytes=len(wire),key=frame['key'],dirty=frame['dirty'],surface=len(frame['surface']),
                    awaiting=self.awaiting)
                # Archive actual packets only. Deltas include their key for offline playback.
                if not frame['key']:wire=self.seed['wire']+wire
            elif wire[3]==50:
                meta=wire[stop+1:-2]
                count=int.from_bytes(meta[:4],'little')>>23
                head=int.from_bytes(meta[:4],'little')
                assert all(int.from_bytes(meta[i:i+4],'little')>>12==head>>12 for i in range(0,len(meta),16))
                info.update(epoch=(head>>12)&2047,ops=count,side=len(meta),bytes=len(wire))
            if page<2 and pc>>8!=0xfe8200:
                n=seq%4
                if n==0:info.update(vga=pc>>16,flips=pc&65535)
                elif n==1:info.update(peak=pc&0xffffff,under=pc>>24)
                elif n==2 and (led>>8)==6:
                    info.update(compute=pc>>21,submit=(pc>>11)&1023,wait=pc&2047)
                elif n==2:info.update(bytes_read=(pc>>20)*256,low=pc>>10&1023,high=pc&1023)
            if status&192 or led&0xe000:raise RuntimeError('FPGA status error',info)
            text=''
            if page>=2:
                text='\n'.join(data[i:i+80].decode('ascii','replace').replace('\0',' ').rstrip() for i in range(0,2400,80))
            return info,wire,text
        raise RuntimeError('no valid frame')
    def wait(self,label,page,led=None,phrase='',test=lambda f:True,secs=15):
        self.s.reset_input_buffer();self.buf.clear()
        end=time.monotonic()+secs;last=None
        while time.monotonic()<end:
            try:f,wire,t=self.get(end)
            except RuntimeError as e:
                if str(e)=='no valid frame':break
                raise
            last=(f,t)
            if f['page']!=page or (led!=None and f['led']!=led) or phrase not in t or not test(f):continue
            f.update(label=label);self.marks.append(f)
            print(label,f,flush=True)
            (self.path/'records.json').write_text(json.dumps(self.marks,indent=2))
            (self.path/(label+'.pkt')).write_bytes(wire)
            if t:(self.path/(label+'.txt')).write_text(t,encoding='utf8')
            return f
        raise RuntimeError('frame timeout '+label,last)
    def send(self,op,key=0):
        assert self.ok
        with self.lock:self.s.write(bytes((213,op,key,255-op,255-key)))
    def tap(self,key,hold=.05):
        self.send(49,key);time.sleep(hold);self.send(50,key);time.sleep(.025)
    def line(self,s):
        chars='abcdefghijklmnopqrstuvwxyz0123456789 ./-'
        scan=[28,50,33,35,36,43,52,51,67,59,66,75,58,49,68,77,21,45,27,44,60,42,29,34,53,26,69,22,30,38,37,46,54,61,62,70,41,73,74,78]
        for ch in s:
            if ch in '>^<':
                self.send(49,18);time.sleep(.006);self.tap({'>':73,'^':54,'<':65}[ch],.01);self.send(50,18);time.sleep(.006)
            else:self.tap(scan[chars.index(ch)],.01)
        self.tap(90,.018)
    def shell(self,first=True):
        d=self.wait('mounted' if first else 'again',2,0x1000,'restored A g3',secs=25)
        assert d['reads'] and d['flags']&0xc0==192 and not d['flags']&32
        if first:
            self.line('cat work/note');self.wait('note',2,4096,'hello\nworld\nthird\ns2>')
            self.line('echo hi^cat^cat^cat>temp');self.wait('pipe',2,4096,'cat>temp\ns2>')
            self.line('cat temp');self.wait('temp',2,4096,'cat temp\nhi\ns2>')
            self.line('exit')
        else:
            self.line('cat temp');self.wait('discard',2,4097,'error: not found')
            self.tap(118)
        return d
