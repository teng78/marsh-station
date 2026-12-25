// Compare every RGB444 component to the native GPU's actual Verilator output.
// Read .aux when present, otherwise derive the sideband from the .gpu MMIO stream.
using System;
using System.IO;
using System.Diagnostics;
using System.Collections.Generic;
namespace Nexys {
static class RasterTest9 {
    static int[] map=new int[4096],pixels=new int[480000];
    static int n,bad,gridCount,sampled,auxCount,dimFrames;
    static bool strict,allDims;
    static long[] kinds=new long[4];
    static List<double> times=new List<double>();
    static int Light(int h,int l,int u){
        return Math.Min(255,Math.Max(0,80+((h+4*(h-l)+3*(h-u))>>3)));
    }
    static void Check(string path){
        int cam=0,env=0,xy=0,wh=0,ink=0,total=0;
        bool wet=false,surface=false;
        int[] heights=new int[4608];
        byte[] grid=new byte[4608];
        List<int> command=new List<int>();
        using(var reader=new BinaryReader(new MemoryStream(File.ReadAllBytes(path))))while(reader.BaseStream.Position<reader.BaseStream.Length){
            int a=reader.ReadInt32(),d=reader.ReadInt32();
            switch(a){
                case 4:xy=d;break;
                case 8:wh=d;break;
                case 12:ink=d;break;
                case 48:cam=d;break;
                case 52:env=d;break;
                case 56:
                    command.Add(d&4095);command.Add(xy&0x07ff07ff);command.Add(wh);command.Add(ink);
                    kinds[d&3]++;
                    if((d&3)==2 && (ink&63)==47)surface=true;
                    break;
                case 72:wet=(d&1)!=0;total=0;break;
                case 76:
                    for(int k=0;k<2 && total<4608;k++,total++){
                        int h=heights[total]=(short)(d>>(16*k));
                        int left=(total%96==0)?h:heights[total-1],up=total<96?h:heights[total-96];
                        grid[total]=(byte)(wet?Light(h,left,up):h);
                    }
                    break;
            }
        }
        int[] ops=command.ToArray();
        if(surface)gridCount++;
        if(File.Exists(path+".aux")){
            auxCount++;
            byte[] aux=File.ReadAllBytes(path+".aux");
            int head=BitConverter.ToInt32(aux,4104);
            if(aux.Length!=8720 || BitConverter.ToInt32(aux,4108)!=0x3856524e ||
               (int)((uint)head>>23)!=ops.Length/4 || BitConverter.ToInt32(aux,4096)!=cam ||
               BitConverter.ToInt32(aux,4100)!=env || (head&1)!=(surface?1:0) ||
               (surface && ((head&2)!=0)!=wet))throw new InvalidDataException(path+" metadata");
            Buffer.BlockCopy(aux,0,ops,0,ops.Length*4);
            if(surface)Buffer.BlockCopy(aux,4112,grid,0,4608);
            cam=BitConverter.ToInt32(aux,4096);env=BitConverter.ToInt32(aux,4100);wet=(head&2)!=0;
        }else if(strict)throw new InvalidDataException(path+" missing .aux");
        byte[] raw=File.ReadAllBytes(path+".raw");
        if(raw.Length!=960000)throw new InvalidDataException(path+" size");
        var watch=Stopwatch.StartNew();
        Raster9.Paint(pixels,ops,cam,env,16,surface?grid:null,wet);
        byte[] sample=Raster9.Sample(pixels);
        watch.Stop();
        if(n>0)times.Add(watch.Elapsed.TotalMilliseconds);
        int mismatch=0;
        for(int j=0;j<480000;j++){
            int q=(raw[j*2]|raw[j*2+1]<<8)&4095;
            if(map[q]!=pixels[j]){
                if(mismatch<2 && bad<10)Console.WriteLine("{0} ({1},{2}) rtl={3:x6} cpu={4:x6} env={5:x8} cam={6:x8}",
                   path,j%800,j/800,map[q],pixels[j],env,cam);
                mismatch++;
            }
        }
        if(mismatch!=0){if(bad<10)Console.WriteLine("different pixels = "+mismatch);bad++;}
        for(int j=0;j<19200;j++){
            int offset=((j/160*5+2)*800+(j%160*5+2))*2;
            int q=raw[offset]|raw[offset+1]<<8;
            if(sample[j]!=((q>>4&224)|(q>>3&28)|(q>>2&3)))sampled++;
        }
        if(allDims)for(int dim=0;dim<16;dim++){
            Raster9.Paint(pixels,ops,cam,env,dim,surface?grid:null,wet);
            for(int j=0;j<480000;j++){
                int q=(raw[j*2]|raw[j*2+1]<<8)&4095;
                int b=(q&15)*dim/16,g=(q>>4&15)*dim/16,r=(q>>8)*dim/16;
                if(pixels[j]!=map[r*256+g*16+b])throw new Exception(path+" dim="+dim+" pixel="+j);
            }
            dimFrames++;
        }
        n++;
    }
    public static int Main(string[] args){
        for(int q=0;q<4096;q++)map[q]=(q>>8)*0x110000+(q>>4&15)*0x1100+(q&15)*17;
        foreach(string root in args){
            if(root=="--strict-aux"){strict=true;continue;}
            if(root=="--dims"){allDims=true;continue;}
            if(File.Exists(root))Check(root);
            else foreach(var raw in Directory.GetFiles(root,"*.gpu.raw"))Check(raw.Substring(0,raw.Length-4));
        }
        Console.WriteLine("frames={0} aux={1} surfaces={2} pixels={3} mismatched_frames={4} bad_rgb332_samples={5}",
            n,auxCount,gridCount,n*480000L,bad,sampled);
        if(allDims)Console.WriteLine("additional full dim 0..15 frames verified = "+dimFrames);
        Console.WriteLine("boxes={0} text={1} sprite={2} mark={3}",kinds[0],kinds[1],kinds[2],kinds[3]);
        if(times.Count>0){
            times.Sort();
            double sum=0;
            foreach(double t in times)sum+=t;
            Console.WriteLine("Paint + Sample, first JIT frame excluded. avg={0:f3} ms median={1:f3} ms p95={2:f3} ms fps={3:f1}",
                sum/times.Count,times[times.Count/2],times[times.Count*95/100],1000*times.Count/sum);
        }
        return bad==0 && n>0 && sampled==0?0:1;
    }
}
}
