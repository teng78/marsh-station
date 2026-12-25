using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Drawing;
using System.Drawing.Imaging;
using System.Windows.Forms;
using System.Diagnostics;
namespace Nexys {
partial class Window {
    static void Require(bool b,string msg){if(!b)throw new InvalidDataException(msg);}
    static void Checksum(byte[] buf) {
        int c=65535;
        for(int j=4;j<buf.Length-2;j++){
            c^=buf[j]<<8;
            for(int k=0;k<8;k++)c=((c<<1)^((c&32768)!=0?0x1021:0))&65535;
        }
        buf[buf.Length-2]=(byte)(c>>8);buf[buf.Length-1]=(byte)c;
    }
    static int Tail(byte[] b){int j=20;while(b[j]>0)j+=2;return j+1;}
    static byte[] Stamp(byte[] src,int seq,int epoch){
        byte[] b=(byte[])src.Clone();b[10]=(byte)seq;
        if(b[3]==50){
            b[11]=(byte)((b[11]&239)|((1-epoch%2)<<4));
            for(int i=Tail(b);i<b.Length-2;i+=16){
                b[i+1]=(byte)((b[i+1]&15)|(epoch<<4));
                b[i+2]=(byte)((b[i+2]&128)|((epoch>>4)&127));
            }
        }
        Checksum(b);return b;
    }
    void Screenshot(string dir,string name,Frame frame,string note){
        if(scene!=null)scene.Dispose();
        current=frame;link.Port="回放";link.Live=frame!=null;focused=true;fps=15.4;
        link.Note=note;scene=frame==null?null:frame.Draw(assist);
        ClientSize=new Size(832,710);
        using(var bmp=new Bitmap(832,710)){
            using(var g=Graphics.FromImage(bmp)){
                g.Clear(BackColor);OnPaint(new PaintEventArgs(g,new Rectangle(0,0,832,710)));
            }
            bmp.Save(Path.Combine(dir,name+".png"),ImageFormat.Png);
        }
    }
    static void Sweep(string dir){
        var files=File.ReadAllLines(Path.Combine(dir,"files.txt"));
        int[] rgb=new int[480000];int index=0,errors=0;
        long area=0,wrong=0,inkWrong=0;
        using(var log=new StreamWriter(Path.Combine(dir,"comparison.csv"))){
            log.WriteLine("id,characters,area,errors,inkErrors,sampledBackdrop");
            foreach(string name in files){
                Frame frame=null;var parser=new Parser{Output=f=>frame=f};
                foreach(byte b in File.ReadAllBytes(Path.Combine(dir,index+".pkt")))parser.Feed(b);
                Require(frame!=null && frame.Commands!=null,name+" malformed");
                using(var image=frame.Draw(true)){
                    var bits=image.LockBits(new Rectangle(0,0,800,600),ImageLockMode.ReadOnly,PixelFormat.Format32bppRgb);
                    System.Runtime.InteropServices.Marshal.Copy(bits.Scan0,rgb,0,rgb.Length);image.UnlockBits(bits);
                }
                byte[] raw=File.ReadAllBytes(name+".raw");int n=0,bad=0,inkBad=0;
                var ops=frame.Commands;
                for(int i=0;i<ops.Length;i+=4){
                    if((ops[i]&3)!=1)continue;
                    int x=ops[i+1]&2047,y=ops[i+1]>>16&2047,w=ops[i+2]&1023,h=ops[i+2]>>16&1023;
                    for(int j=y;j<y+h;j++)for(int k=x;k<x+w;k++){
                        int p=j*800+k,v=raw[p*2]+256*raw[2*p+1];
                        int want=(v>>8)*0x110000+(v>>4&15)*0x1100+(v&15)*17;
                        if((rgb[p]&0xffffff)!=want){
                            bad++;
                            if(v==((ops[i+2]>>26&63)*64+(ops[i+2]>>10&63)))inkBad++;
                        }
                        n++;
                    }
                }
                area+=n;wrong+=bad;inkWrong+=inkBad;if(bad!=0)errors++;
                Require(bad==0 || (frame.SampledBackdrop && inkBad==0),name+" unexplained glyph area");
                log.WriteLine("{0},{1},{2},{3},{4},{5}",name,frame.Fields,n,bad,inkBad,frame.SampledBackdrop);index++;
            }
        }
        File.WriteAllText(Path.Combine(dir,"result.txt"),string.Format("pages {0}, pixels {1}, mismatched pages {2}, errors {3}, foreground errors {4}",index,area,errors,wrong,inkWrong));
        Require(inkWrong==0,"foreground mismatch");
    }
    static void SelfTest(string dir){
        Func<string,byte[]> sample=name=>File.ReadAllBytes(Path.Combine(dir,"../after/"+name+".pkt"));
        var ok=sample("loss204");var old=sample("play000");var events=new List<Frame>();
        var parser=new Parser{Output=f=>events.Add(f)};
        Action<byte[],int> feed=(b,count)=>{
            int n=events.Count;
            for(int i=0;i<b.Length;i++)parser.Feed(b[i]);
            Require(events.Count==n+count,"published "+events.Count+" at "+n+" length "+b.Length);
        };
        using(var report=new StreamWriter(Path.Combine(dir,"test.log"))){
            feed(Stamp(old,253,2046),1);feed(Stamp(ok,255,2047),1);
            feed(Stamp(ok,255,2047),0);feed(Stamp(old,254,2046),0);
            feed(Stamp(ok,0,0),1);feed(Stamp(old,1,2046),0);feed(Stamp(old,1,0),0);
            report.WriteLine("PASS skipped, duplicate, reordered, stale generation, epoch collision, wrap 255 and 2047");
            byte[] bad=Stamp(old,1,1);bad[100]^=8;feed(bad,0);
            bad=Stamp(old,1,1);bad[Tail(bad)+17]^=16;Checksum(bad);feed(bad,0);
            bad=Stamp(old,1,1);bad[Tail(bad)+3]=255;Checksum(bad);feed(bad,0);
            bad=Stamp(old,1,1);bad[3]=51;feed(bad,0);
            bad=Stamp(old,1,1);bad[11]^=16;Checksum(bad);feed(bad,0);
            int j=1;
            foreach(int cut in new[]{2,4,12,100,Tail(ok)+3,Tail(ok)+33,ok.Length-1}){
                feed(Stamp(ok,j,j).Take(cut).ToArray(),0);
                j++;byte[] next=Stamp(old,j,j);feed(next,1);
                Require(events.Last().Wire.SequenceEqual(next),"spliced");j++;
            }
            parser.Reset();feed(Stamp(old,0,0),1);
            report.WriteLine("PASS wrong CRC, mixed records, length, unknown version, wrong front, 7 truncations, reconnect");
            var timer=Stopwatch.StartNew();
            string[] pages={"desk001","fire","ready000","auto008","freeze000","sort4_496","fib99_99","gen3_1_0","gen3_1_2","hover2","note","1cpu","negative000","win204","loss204"};
            pages[1]="acc001";
            var stream=Array.ConvertAll(pages,s=>sample(s));
            for(int t=1;t<=600;t++){
                var data=Stamp(stream[t%stream.Length],t,t);
                feed(data,1);
                if(t%13==0){
                    var f=events.Last();Require(data.SequenceEqual(f.Wire),"slow reader stale");
                    using(var bmp=f.Draw(true)){Require(bmp.Width==800,"width");}
                }
            }
            report.WriteLine("PASS rapid switches + slow paint, 600 inputs, {0} ms",timer.ElapsedMilliseconds);
            using(var view=new Window(null,true)){
                view.Screenshot(dir,"loading",null,"等待 NXV1 / NXV2 画面 · 请加载镜像位流");
                view.Screenshot(dir,"timeout",null,"画面中断 · 等待重新同步");
                view.Screenshot(dir,"reconnect",null,"等待 USB 连接 · 检查电源和 PROG 接口");
                int n=0;
                foreach(string page in new[]{"ready000","note","gen3_1_1","win204","desk001","1bench","loss204"}){
                    parser.Reset();feed(sample(page),1);
                    view.Screenshot(dir,page,events.Last(),"");
                    if(page=="desk001"){
                        view.mouseTest=true;view.Screenshot(dir,"mouse",events.Last(),"");
                        view.keyboard=false;view.Screenshot(dir,"off",events.Last(),"");
                        view.keyboard=true;view.mouseTest=false;
                    }
                    n++;
                }
                view.assist=false;view.Screenshot(dir,"raw",events.Last(),"");
                view.assist=true;view.Message("帧校验失败，等待完整画面");view.Screenshot(dir,"error",events.Last(),"");
                if(view.scene!=null)view.scene.Dispose();
                view.title.Dispose();view.main.Dispose();view.mono.Dispose();view.timer.Dispose();
                report.WriteLine("PASS Windows GDI window renders, {0} page types plus loading, timeout, reconnect, mouse, disabled, raw and warning",n);
            }
            int legacy=0;
            foreach(var p in Directory.GetFiles(Path.Combine(dir,"../before"),"*.pkt")){
                parser.Reset();feed(File.ReadAllBytes(p),1);
                Require(events.Last().Commands==null,"legacy protocol");
                using(var bmp=events.Last().Draw(true))legacy++;
            }
            report.WriteLine("PASS NXV1 old bitstream compatibility {0}",legacy);
        }
    }
}
}
