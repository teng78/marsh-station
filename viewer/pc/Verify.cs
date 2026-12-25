using System;
using System.Text;
using System.Drawing.Imaging;
using System.IO;
using System.Threading;
namespace Nexys {
static class Verify {
    static Link link=new Link();static string dir;static StreamWriter log;
    static string Text(Frame f){return Encoding.ASCII.GetString(f.Data).Replace('\0',' ');}
    static Frame Wait(string name,int page,int led,string word=""){
        Frame got=null;int count=link.Total;
        for(int i=0;i<600;i++){
            Thread.Sleep(15);var f=link.Latest;
            if(f!=null && link.Live && link.Total>=count+2 && f.Page==page &&
                (led<0?(f.Led>>8)==17:f.Led==led) && (word=="" || Text(f).Contains(word))){
                got=f;break;
            }
        }
        if(got==null){
            var z=link.Latest;
            throw new Exception(name+" timeout "+link.Note+(z==null?"":z.Led.ToString("X4")+(z.Page>1?Text(z).Trim():"")));
        }
        string file=Path.Combine(dir,name);
        NativePacket.Save(file+".pkt",got);
        using(var b=got.Draw(got.Native))b.Save(file+".png",ImageFormat.Png);
        log.WriteLine("{0} {1} LED={2:X4} PC={3:X8} seq={4} bytes={5} CRC errors={6} skips={7}",DateTime.Now.ToString("O"),name,got.Led,got.PC,got.Seq,got.Wire.Length,link.Bad,link.Lost);
        return got;
    }
    static void Tap(int key){link.Send(49,key);Thread.Sleep(32);link.Send(50,key);Thread.Sleep(28);}
    static Frame Packet(string path){return NativePacket.Load(path);}
    public static void LiveScores(string target){
        dir=target;Directory.CreateDirectory(dir);
        using(log=new StreamWriter(Path.Combine(dir,"uart.txt")){AutoFlush=true}){
            try{
                link.Start();
                Wait("desktop",0,0x340);
                link.Send(55,0);Thread.Sleep(350);Tap(22);
                Wait("ready",1,0x1000);Tap(90);Wait("playing",1,-1);
                // Turn first so a burst records a nonzero shot count and a negative score.
                Tap(245);link.Send(49,245);Thread.Sleep(930);link.Send(50,245);
                link.Send(49,41);Thread.Sleep(560);link.Send(50,41);
                DateTime stop=DateTime.UtcNow.AddSeconds(36),next=DateTime.MinValue;
                var strip=new ScoreStrip(b=>{if(b!=0)link.Send(51,0);link.Send(56,b);});
                Frame prev=null;int n=0;
                while(DateTime.UtcNow<stop){
                    Thread.Sleep(12);
                    DateTime now=DateTime.UtcNow;
                    if(now>next){link.Send(52,0);next=now.AddMilliseconds(150);}
                    strip.Tick(now);
                    var f=link.Latest;
                    if(!link.Live || f==null || f==prev)continue;
                    prev=f;
                    if(f.Page!=1 || (f.Led>>8)!=21)continue;
                    strip.Receive(f,now);
                    File.WriteAllBytes(Path.Combine(dir,(++n).ToString("D4")+".pkt"),f.Wire);
                    if(!strip.Complete)continue;
                    using(var bmp=f.Draw(true,strip))bmp.Save(Path.Combine(dir,"screen.png"),ImageFormat.Png);
                    using(var bmp=f.Draw(true))bmp.Save(Path.Combine(dir,"sampled.png"),ImageFormat.Png);
                    log.WriteLine("Restored on packet "+n+" errors="+link.Bad);
                    if(link.Bad!=0)throw new Exception("bad CRC");
                    Tap(118);Wait("back",1,0x1000);Tap(118);Wait("home",0,0x340);
                    log.WriteLine("PASS automatic score readback on live DDR game");return;
                }
                throw new Exception("final score was not restored");
            }catch(Exception ex){log.WriteLine(ex.ToString());Environment.ExitCode=1;}
            finally{link.Send(56,0);link.Send(52,0);Thread.Sleep(80);link.Stop();}
        }
    }
    public static void Scores(string dir,string prefix){
        try {
            int next=0;
            var s=new ScoreStrip(b=>next=b);
            var preview=Packet(prefix+".pkt");
            var now=DateTime.UtcNow;
            s.Receive(preview,now);
            foreach(int i in new[]{21,22,46,47}){
                if(next!=i)throw new Exception("wrong request "+next+" expected "+i);
                var band=Packet(Path.Combine(dir,i.ToString("D2")+".pkt"));
                s.Receive(band,now);
                s.Receive(band,now); // an extra copy must not advance the state
            }
            if(next!=0 || s.Complete)throw new Exception("missing second preview");
            s.Receive(preview,now);
            if(!s.Complete)throw new Exception("valid readback rejected");
            using(var bmp=preview.Draw(true,s))bmp.Save(prefix+".scores.png",ImageFormat.Png);
            using(var bmp=preview.Draw(true))bmp.Save(prefix+".before.png",ImageFormat.Png);
            preview.Data[98*160+4]^=1;
            s.Receive(preview,now);
            if(s.Complete)throw new Exception("accepted stale statistics");
            for(int k=1;k<=3;k++)s.Tick(now.AddSeconds(k));
            if(!s.Failed || next!=0)throw new Exception("timeout");
            s.Clear();
            preview.Data[98*160+4]^=1;
            s.Receive(preview,now);
            preview.Led=0x1000;
            s.Receive(preview,now);
            if(next!=0 || s.Complete || s.Failed)throw new Exception("page change");
        }catch(Exception e){File.WriteAllText(prefix+".failure",e.ToString());Environment.ExitCode=1;}
    }
    public static void Bands(string dir,string prefix){
        try{
            byte[] lo=new byte[480000],hi=new byte[480000];
            for(int j=1;j<=50;j++){
                var f=Packet(Path.Combine(dir,j.ToString("D2")+".pkt"));
                if(f.PC!=0xfe820000u+j)throw new InvalidDataException(dir);
                Buffer.BlockCopy(f.Data,0,j<=25?lo:hi,((j-1)%25)*19200,19200);
            }
            byte[] v=Packet(prefix+".pkt").Preview();
            using(var bmp=Window.Restore(lo,hi,v)){
                if(bmp==null)throw new InvalidDataException("sample mismatch");
                bmp.Save(prefix+".full.png",ImageFormat.Png);
            }
            v[0]^=1;
            if(Window.Restore(lo,hi,v)!=null)throw new InvalidDataException("bad preview was accepted");
        }catch(Exception e){File.WriteAllText(prefix+".failure",e.ToString());Environment.ExitCode=1;}
    }
    public static void Run(string path){
        dir=path;Directory.CreateDirectory(path);
        using(log=new StreamWriter(Path.Combine(path,"uart.txt")){AutoFlush=true}){
            try{
                link.Start();
                Frame f=Wait("desktop",0,0x340);
                var parser=new Parser();int ok=0;parser.Output=x=>ok++;
                if(f.Seed!=null){foreach(byte x in f.Seed)parser.Feed(x);ok=0;}
                var bytes=(byte[])f.Wire.Clone();bytes[22]^=1;
                foreach(byte x in bytes)parser.Feed(x);
                foreach(byte x in f.Wire)parser.Feed(x);
                if(ok!=1 || parser.Errors==0)throw new Exception("resync");
                log.WriteLine("CRC injection and resync PASS");
                link.Send(49,244);link.Send(49,244);Wait("right",0,0x341);
                link.Send(52,0);Tap(242);Wait("down",0,0x343);Tap(28);Wait("left",0,0x342);
                Tap(90);Wait("lab",0,0x606);Tap(61);Wait("programs",3,0x400,"C PROGRAMS");
                Tap(45);Wait("sort",3,0x403,"-9 -4 0 3 7 7 12 19");
                Tap(118);Wait("labBack",0,0x606);Tap(118);Wait("back",0,0x342);Tap(37);Wait("cpu",3,0x500,"SYSTEM / CPU");
                Tap(50);Wait("bench",3,0x501,"0000003F   PASS");
                Tap(118);Wait("back2",0,0x343);Tap(30);Wait("shell",2,0x1000,"s2>");
                foreach(int k in new int[]{36,33,51,68,41,67,67,90})Tap(k);
                Wait("echo",2,0x1000,"echo ii");
                foreach(int k in new int[]{36,34,67,44,90})Tap(k);
                Wait("back3",0,0x341);Tap(22);Wait("ready",1,0x1000);Tap(90);Wait("play",1,-1);
                Tap(41);Tap(45);Wait("reload",1,-1);Tap(118);Wait("again",1,0x1000);
                Tap(118);Wait("end",0,0x340);log.WriteLine("PASS "+link.Port+" total="+link.Total);
            }catch(Exception ex){log.WriteLine(ex.ToString());Environment.ExitCode=1;}
            finally{link.Send(52,0);Thread.Sleep(50);link.Stop();}
        }
    }
}
}
