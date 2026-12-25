using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;

namespace Nexys {
partial class Window {
    // Replay bytes recovered from the RTL UART pin, never a mocked frame decoder.
    static void Check8(string path){
        var bytes=File.ReadAllBytes(Path.Combine(path,"clean.bin"));
        var accepted=new List<Frame>();
        var p=new Parser{Output=f=>accepted.Add(f)};
        Action<byte[],int> feed=(b,expected)=>{
            int n=accepted.Count;
            foreach(byte v in b)p.Feed(v);
            Require(accepted.Count==n+expected,"publish count "+n+" / "+expected);
        };
        feed(bytes,42);
        Require(p.Errors==0 && p.Dropped==0 && p.Awaiting==0,"clean stream");
        var refs=accepted.ToArray();
        for(int i=0;i<refs.Length;i++)Require(refs[i].Seq==i,"sequence");
        Require(refs[0].Key && refs[0].Commands.Length==1024 && refs[0].Surface.Length==4608,"first");
        Require(refs[8].Key && refs[8].Commands.Length==0 && refs[8].Surface==null,"empty");
        Require(refs[9].Surface.Length==4608 && !refs[9].Key,"grid added after empty");
        Require(refs[15].Commands.Length==1024 && refs[15].Surface==null,"max after empty");
        Require(refs[30].Data.Length==19200 && refs[36].Key,"aperture return");
        byte[] key=refs[0].Wire,delta=refs[1].Wire;
        p.Reset();
        feed(delta,0);Require(p.Awaiting==1,"missing reference");
        feed(key,1);feed(delta,1);feed(delta,0);
        feed(refs[3].Wire,1);feed(refs[2].Wire,0);
        Require(accepted.Last().Surface.SequenceEqual(refs[3].Surface),"independent delta");
        p.Reset();feed(key,1);
        foreach(int i in new[]{11,28,32,36,38,39,108+1,108+12}){
            byte[] b=(byte[])delta.Clone();
            b[i]^=(byte)(i==11 || i==109?16:i==120?0:1);
            if(i==120){b[108]|=2;b[120]=63;}
            Checksum(b);feed(b,0);
        }
        byte[] damage=(byte[])delta.Clone();damage[24]^=1;feed(damage,0);
        feed(refs[2].Wire,1);
        Require(accepted.Last().Commands.SequenceEqual(refs[2].Commands),"bad delta poisoned seed");
        foreach(int cut in new[]{1,4,20,39,43,107,109,delta.Length-1}){
            p.Reset();feed(key,1);
            feed(delta.Take(cut).ToArray(),0);feed(refs[2].Wire,1);
        }
        p.Reset();feed(key,1);
        damage=(byte[])refs[8].Wire.Clone();damage[33]^=1;feed(damage,0);
        feed(refs[9].Wire,0);feed(refs[16].Wire,1);feed(refs[17].Wire,1);
        Require(p.Errors>0 && p.Dropped>0,"CRC and identity diagnostics");
        // Two full generations across the UART and framebuffer counter wraps.
        var a=(byte[])refs[8].Wire.Clone();a[10]=a[36]=255;a[11]&=239;a[29]=240;a[30]=127;Checksum(a);
        var z=(byte[])refs[8].Wire.Clone();z[10]=z[36]=0;z[29]=z[30]=0;Checksum(z);
        p.Reset();feed(a,1);feed(z,1);feed(a,0);
        var stale=(byte[])z.Clone();stale[10]=stale[36]=1;stale[25]^=16;Checksum(stale);feed(stale,0);
        // A malformed replacement seed must not displace the verified one.
        p.Reset();feed(key,1);
        var forged=(byte[])refs[8].Wire.Clone();forged[32]^=64;Checksum(forged);
        feed(forged,0);feed(delta,1);
        var native=refs.Where(f=>f.Native).ToArray();
        foreach(var f in native){using(var bmp=f.Draw(true))Require(bmp.Width==800 && bmp.Height==600,"native");}
        Stopwatch timer=Stopwatch.StartNew();
        const int rounds=6;
        for(int i=0;i<rounds;i++)foreach(var f in native)using(var bmp=f.Draw(true))Require(bmp.Width==800,"loop");
        using(var log=new StreamWriter(Path.Combine(path,"dotnet.log"))){
            log.WriteLine("PASS 42 complete UART packets, maximum/empty command counts, grid lifetime, 5x5 aperture and return");
            log.WriteLine("PASS missing/repeated/reordered/skipped deltas, checksum, front, identity, invalid entries, malformed seed, truncations, both counter wraps");
            log.WriteLine("C# Draw(true) including GDI copies, {0} frames {1} ms",native.Length*rounds,timer.ElapsedMilliseconds);
        }
    }
}
}
