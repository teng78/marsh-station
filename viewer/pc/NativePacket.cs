using System;
using System.IO;
namespace Nexys {
// The only dependency a delta may use is one independently CRC-checked key.
// All unchanged commands have the current producer's count/epoch restored.
static class NativePacket {
    public static int Length(byte[] b){
        int result=110;
        for(int i=40;i<108;i++)
            for(int mask=b[i];mask!=0;mask&=mask-1)result+=16;
        return result;
    }
    public static bool Expand(Frame f,Frame seed){
        byte[] b=f.Wire;
        if(!f.DDR || (f.Status&0xe8)!=40 || f.Page>1 || b[37]>1)return false;
        f.Native=true;f.Key=b[37]!=0;
        if(f.Key){
            if(b[36]!=f.Seq || b[38]!=0 || b[39]!=0)return false;
            seed=null;
        }else{
            if(seed==null || !seed.Key || seed.Page!=f.Page || b[36]!=seed.Seq)return false;
            int n=seed.Wire.Length,d=(f.Seq-seed.Seq)&255;
            if(d<1 || d>7 || seed.Wire[n-2]!=b[39] || seed.Wire[n-1]!=b[38])return false;
            f.Seed=seed.Wire;
        }
        f.Camera=BitConverter.ToInt32(b,20);f.Env=BitConverter.ToInt32(b,24);
        int head=BitConverter.ToInt32(b,28);
        int count=(int)((uint)head>>23);
        f.Epoch=head>>12&2047;
        if(count>256 || (head&4092)!=0 || ((f.Status>>4^f.Epoch)&1)!=1 ||
           BitConverter.ToUInt32(b,32)!=0x3856524eu)return false;
        f.Commands=new int[count*4];f.Wet=(head&2)!=0;
        if((head&1)!=0)f.Surface=new byte[96*48];
        int p=108;
        for(int j=0;j<544;j++){
            bool dirty=(b[40+j/8]&(1<<(j&7)))!=0;
            if(j<256){
                if(j>=count){if(dirty)return false;continue;}
                if(dirty){
                    Buffer.BlockCopy(b,p,f.Commands,j*16,16);p+=16;
                    if(((f.Commands[j*4]^head)&~4095)!=0)return false;
                }else{
                    if(seed==null || j*4>=seed.Commands.Length)return false;
                    Array.Copy(seed.Commands,j*4,f.Commands,j*4,4);
                    f.Commands[j*4]=(head&~4095)|(f.Commands[j*4]&4095);
                }
            }else{
                if(f.Surface==null){if(dirty)return false;continue;}
                int at=(j-256)*16;
                if(dirty){
                    Buffer.BlockCopy(b,p,f.Surface,at,16);p+=16;
                }else{
                    if(seed==null || seed.Surface==null)return false;
                    Array.Copy(seed.Surface,at,f.Surface,at,16);
                }
            }
        }
        if(p!=b.Length-2 || !Validate(f.Commands,head))return false;
        bool usesGrid=false;
        for(int i=0;i<f.Commands.Length;i+=4)if((f.Commands[i]&3)==2){
            int id=f.Commands[i+3]&63;
            if(id>47)return false;
            usesGrid|=id==47;
        }
        return usesGrid==(f.Surface!=null);
    }
    public static bool Validate(int[] commands,int header) {
        for(int i=0;i<commands.Length;i+=4){
            int op=commands[i],wh=commands[i+2],xy=commands[i+1];
            int w=wh&1023,h=wh>>16&1023;
            if(((op^header)&~4095)!=0 || w==0 || h==0 ||
               ((xy^commands[1])&2048)!=0 || (xy&0xf800f000u)!=0)return false;
            if((op&3)==1){
                int z=h/7;
                if(z<1 || h%7!=0 || w%(6*z)!=0 || w>24*z || (op>>2&1023)!=(256+z/2)/z)return false;
                for(int j=0;j<w/(6*z);j++){
                    int c=commands[i+3]>>(8*j)&255;
                    if(c<32 || c>126)return false;
                }
            }
        }
        return true;
    }
    // Archives are re-playable copies of the source packets, not re-encoded images.
    public static void Save(string path,Frame f){
        using(var stream=File.Create(path)){
            if(f.Seed!=null)stream.Write(f.Seed,0,f.Seed.Length);
            stream.Write(f.Wire,0,f.Wire.Length);
        }
    }
    public static Frame Load(string path){
        var data=File.ReadAllBytes(path);
        var p=new Parser();Frame f=null;int n=0;
        p.Output=v=>{n++;f=v;};
        foreach(byte b in data)p.Feed(b);
        if(f==null || p.Errors!=0 || p.Dropped!=0 ||
           n!=(f.Seed==null?1:2) || data.Length!=f.Wire.Length+(f.Seed==null?0:f.Seed.Length))
             throw new InvalidDataException(path);
        return f;
    }
}
}
