using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.IO.Ports;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Threading;
using Microsoft.Win32;
namespace Nexys {
class Frame {
    public byte[] Data,Wire;
    public int Page,Dim,Cursor,Led,Seq,Switches;
    public uint PC;
    public bool Blink,DDR;
    public int Status,Audio;
    internal static int[] Read(string file) {
        using(var reader=new StreamReader(Assembly.GetExecutingAssembly().GetManifestResourceStream(file)))
            return Array.ConvertAll(reader.ReadToEnd().Split((char[])null,StringSplitOptions.RemoveEmptyEntries),x=>Convert.ToInt32(x,16));
    }
    static readonly int[] pal=Read("palette.hex"),font=Read("display_font.hex");
    public int Meta {get{return BitConverter.ToUInt16(Wire,6);}}
    public int Fields,Epoch=-1;
    public int[] Commands;
    public bool SampledBackdrop,Native,Key,Wet;
    public int Camera,Env;
    public byte[] Surface,Seed;
    public byte[] Preview(){
        if(!Native || Data.Length!=0)return Data;
        int[] rgb=new int[800*600];
        Raster9.Paint(rgb,Commands,Camera,Env,16,Surface,Wet);
        return Data=Raster9.Sample(rgb);
    }
    internal static int SampleColor(int v){return pal[v];}
    [ThreadStatic] static int[] scratch;
    public Bitmap Draw(bool assist=false,ScoreStrip stats=null){
        Fields=0;
        int width=DDR?800:640, height=DDR?600:480,scale=DDR?5:4;
        int[] rgb=scratch;
        if(rgb==null || rgb.Length!=width*height)scratch=rgb=new int[width*height];
        else if(Page>=2)Array.Clear(rgb,0,rgb.Length);
        if(Native && assist){
            Fields=Raster9.Paint(rgb,Commands,Camera,Env,Dim,Surface,Wet);
        }else if(Page<2) {
            Preview();
            int[] lut=Array.ConvertAll(pal,p=>((p>>8)*Dim/16)*0x110000+((p>>4&15)*Dim/16)*0x1100+((p&15)*Dim/16)*17);
            if(Commands==null && assist && DDR && Dim==16 && (PC>>8)!=0xfe8200 && (Status&0xe8)==40){
                // Dark UI colours lose all of R and B in the original RGB332 reduction.
                // These two RGB444 representatives quantise to exactly the original codes.
                lut[0]=0x111122;lut[4]=0x112233;
                if(Page==0 && (Led>>8)==6){lut[5]=0x112244;lut[37]=0x223355;}
            }
            for(int i=0;i<Data.Length;i++){
                int x=i%160*scale,y=i/160*scale,c=lut[Data[i]];
                for(int j=y*width+x;j<(y+scale)*width;j+=width)for(int k=0;k<scale;k++)rgb[j+k]=c;
            }
        }else for(int i=0;i<Data.Length;i++){
            int x=i%80,y=i/80;
            for(int j=0;j<15;j++){
                int mask=Blink && Cursor==y*128+x && j>=13 ? 255:font[2048+(Data[i]&127)*16+j];
                for(int k=0;k<7;k++) if((mask&(128>>k))!=0)rgb[DDR?(60+y*16+j)*800+80+x*8+k:(15+y*15+j)*640+40+x*7+k]=0xbbffcc;
            }
        }
        if(assist && !Native && Page<2)Fields=Commands!=null ? DrawList.Paint(this,rgb) : Readability.Paint(this,rgb);
        if(assist && Commands==null && stats!=null)stats.Apply(this,rgb);
        var bmp=new Bitmap(width,height,PixelFormat.Format32bppRgb);
        var bits=bmp.LockBits(new Rectangle(0,0,width,height),ImageLockMode.WriteOnly,bmp.PixelFormat);
        Marshal.Copy(rgb,0,bits.Scan0,rgb.Length);bmp.UnlockBits(bits);return bmp;
    }
}
class Link {
    public volatile Frame Latest;
    public volatile string Note="正在识别开发板",Port="";
    public volatile int Total,Bad,Lost;
    public volatile bool Live,Quit;
    readonly object gate=new object();
    readonly Queue<byte[]> queue=new Queue<byte[]>();
    public void Send(int op,int key){
        lock(gate)if(Live){
            if(op==52 && queue.Count>256)queue.Clear();
            queue.Enqueue(new byte[]{213,(byte)op,(byte)key,(byte)~op,(byte)~key});
        }
    }
    Thread worker;
    public void Start(){worker=new Thread(Run){IsBackground=false,Name="Nexys UART"};worker.Start();}
    public void Stop(){Quit=true;worker.Join(1200);}
    static string Detect(){
        string serial=Environment.GetEnvironmentVariable("NEXYS_SERIAL") ?? "";
        if(!System.Text.RegularExpressions.Regex.IsMatch(serial,@"^[A-Za-z0-9]+A$"))return "";
        string uart=serial.Substring(0,serial.Length-1)+"B";
        string path=@"SYSTEM\CurrentControlSet\Enum\FTDIBUS\VID_0403+PID_6010+"+uart+@"\0000\Device Parameters";
        using(var k=Registry.LocalMachine.OpenSubKey(path)){
            if(k!=null){string p=k.GetValue("PortName") as string;
                if(Array.IndexOf(SerialPort.GetPortNames(),p)>=0)return p;}
        }return "";
    }
    void Run(){
        byte[] bytes=new byte[8192];
        while(!Quit){
            try{
                Port=Detect();
                if(Port.Length==0){Note="等待 USB 连接 · 检查 NEXYS_SERIAL 和 PROG 接口";Thread.Sleep(700);continue;}
                using(var s=new SerialPort(Port,2000000,Parity.None,8,StopBits.One)){
                    s.ReadBufferSize=131072;s.ReadTimeout=10;s.WriteTimeout=100;s.Open();
                    Note="等待 NXV1 / NXV2 / NXV3 画面 · 请加载镜像位流";
                    var parser=new Parser();int last=-1,at=Environment.TickCount;
                    parser.Output=f=>{
                        if(last>=0 && ((last+1)&255)!=f.Seq)Lost++;
                        at=Environment.TickCount;last=f.Seq;
                        Latest=f;Total++;Bad=parser.Errors+parser.Dropped;Live=true;
                    };
                    while(!Quit){
                        if(Live && unchecked(Environment.TickCount-at)>900){Live=false;Latest=null;parser.Reset();last=-1;Note="画面中断 · 等待重新同步";}
                        lock(gate)while(queue.Count>0){var e=queue.Dequeue();if(Live)s.Write(e,0,5);}
                        int size=s.BytesToRead;
                        if(size==0){Thread.Sleep(2);continue;}
                        int r=s.Read(bytes,0,Math.Min(size,bytes.Length));
                        for(int i=0;i<r;i++)parser.Feed(bytes[i]);
                    }
                    if(Live)s.Write(new byte[]{213,52,0,203,255},0,5);
                }
            }catch(Exception ex){Note="串口不可用 · "+ex.Message;}
            finally{Live=false;Latest=null;lock(gate)queue.Clear();}
            if(!Quit)Thread.Sleep(650);
        }
    }
}
}
