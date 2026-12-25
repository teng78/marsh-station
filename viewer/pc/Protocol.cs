using System;
using System.Collections.Generic;
namespace Nexys {
// Track potential starts independently so a truncated RLE or long tail
// cannot eat the next valid packet. No frame is published before its CRC.
class Parser {
    class Candidate {
        readonly byte[] buf=new byte[38423+4096];
        int n=4,used,expected,crc=65535,rle,end;
        readonly bool v2,v3;
        public Candidate(byte version) {
            v2=version==50;v3=version==51;buf[0]=78;buf[1]=88;buf[2]=86;buf[3]=version;
        }
        public Frame Frame;
        public bool Feed(byte b){
            if(n>=buf.Length)return false;
            buf[n++]=b;
            if(end!=0 && n>end){
                if(n==end+1)return true;
                if(crc!=buf[n-2]*256+b)return false;
                var f=new Frame{DDR=buf[19]==72,Audio=buf[18],Status=buf[11],Page=buf[4],Dim=buf[5],Cursor=buf[6]+256*(buf[7]&15),Blink=buf[7]>=128,
                    Led=BitConverter.ToUInt16(buf,8),Seq=buf[10],PC=BitConverter.ToUInt32(buf,12),
                    Switches=BitConverter.ToUInt16(buf,16),Data=new byte[v3?0:expected],Wire=new byte[n]};
                if(v2){
                    if(!f.DDR || (f.Status&0xe8)!=40 || f.Page>1)return false;
                    uint header=BitConverter.ToUInt32(buf,rle);
                    int count=(int)(header>>23);
                    f.Commands=new int[4*count];
                    Buffer.BlockCopy(buf,rle,f.Commands,0,count*16);
                    if(count==0 && header!=0)return false;
                    if(count!=0){
                        f.Epoch=(int)(header>>12)&2047;
                        if(((f.Status>>4)&1)==(f.Epoch&1))return false;
                    }
                    if(!NativePacket.Validate(f.Commands,(int)header))return false;
                }
                Buffer.BlockCopy(buf,0,f.Wire,0,n);
                int p=0;
                for(int i=20;i<rle-1;i+=2)for(int j=0;j<buf[i];j++)f.Data[p++]=buf[i+1];
                Frame=f;return false;
            }
            crc^=b<<8;
            for(int i=0;i<8;i++)crc=((crc<<1)^((crc&32768)!=0?0x1021:0))&65535;
            if(n==5){if(b>3)return false;expected=b<2?19200:2400;}
            if(n==6 && b>16)return false;
            if(n<=20)return true;
            if(v3){if(n==108)end=NativePacket.Length(buf)-2;return true;}
            if(rle!=0){
                if(n==rle+4){
                    uint count=BitConverter.ToUInt32(buf,rle)>>23;
                    if(count>256)return false;
                    end=rle+Math.Max(4,(int)count*16);
                }
            }else if((n&1)==1){
                if(b==0){
                    if(used!=expected)return false;
                    rle=n;if(!v2)end=n;
                }else {used+=b;if(used>expected)return false;}
            }
            return true;
        }
    }
    int magic,last=-1,epoch=-1;
    readonly List<Candidate> pending=new List<Candidate>();
    public int Errors,Dropped,Awaiting;
    public Action<Frame> Output;
    Frame lastGraphic,key;
    static bool SameContent(Frame a, Frame b){
        if(a.Native!=b.Native || a.Dim!=b.Dim || a.Commands.Length!=b.Commands.Length || (!a.Native && a.Data.Length!=b.Data.Length))return false;
        if(a.Native){
            if(a.Camera!=b.Camera || a.Env!=b.Env || a.Wet!=b.Wet || (a.Surface==null)!=(b.Surface==null))return false;
            if(a.Surface!=null)for(int i=0;i<a.Surface.Length;i++)if(a.Surface[i]!=b.Surface[i])return false;
        }
        for(int i=0;i<a.Commands.Length;i++)if(a.Commands[i]!=b.Commands[i])return false;
        if(!a.Native)for(int i=0;i<a.Data.Length;i++)if(a.Data[i]!=b.Data[i])return false;
        return true;
    }
    public void Reset(){key=lastGraphic=null;magic=0;last=epoch=-1;pending.Clear();}
    public void Feed(byte b){
        magic=(magic<<8)|b;
        for(int i=pending.Count-1;i>=0;i--){
            Candidate c=pending[i];
            if(c.Feed(b))continue;
            pending.RemoveAt(i);
            if(c.Frame==null){if(i==0)Errors++;continue;}
            Frame f=c.Frame;
            pending.Clear();magic=0;
            if(f.Wire[3]==51 && !NativePacket.Expand(f,key)){
                if(key==null && f.Wire[37]==0)Awaiting++;else Dropped++;
                return;
            }
            int delta=(f.Seq-last)&255;
            if(last>=0 && (delta==0 || delta>=128) ||
               (f.Epoch>=0 && epoch>=0 && ((f.Epoch-epoch)&2047)>=1024)){Dropped++;return;}
            if(f.Epoch>=0){
                if(f.Epoch==epoch && !SameContent(lastGraphic,f)){Dropped++;return;}
                epoch=f.Epoch;lastGraphic=f;
            }
            if(f.Key)key=f;else if(!f.Native)key=null;
            last=f.Seq;
            Output(f);return;
        }
        if(magic>=0x4e585631 && magic<=0x4e585633){
            if(pending.Count==4){pending.RemoveAt(0);Errors++;}
            pending.Add(new Candidate(b));
        }
    }
}
}
