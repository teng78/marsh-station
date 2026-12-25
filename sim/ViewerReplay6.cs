// Load the actual distributed Windows executable. No COM or JTAG access.
using System;
using System.Linq;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Reflection;
using System.IO;
using System.Diagnostics;

public class Replay {
    static object last;
    static int published;
    public static void Observe(object f){last=f;published++;}
    static void Check(bool ok,string message){if(!ok)throw new InvalidDataException(message);}
    public static void Main(string[] args) {
        var asm=Assembly.LoadFrom(Path.GetFullPath("viewer/NexysView.exe"));
        Type protocol=asm.GetType("Nexys.Parser",true),frame=asm.GetType("Nexys.Frame",true);
        var stream=protocol.GetField("Output");var draw=frame.GetMethod("Draw");
        int checkedFrames=0,ink=0;
        Directory.CreateDirectory("outputs/replays");
        foreach(string path in args){
            var parser=Activator.CreateInstance(protocol);
            var feed=(Action<byte>)Delegate.CreateDelegate(typeof(Action<byte>),parser,protocol.GetMethod("Feed"));
            stream.SetValue(parser,Delegate.CreateDelegate(stream.FieldType,typeof(Replay).GetMethod("Observe")));
            var packets=Directory.GetFiles(path,"*.pkt");Array.Sort(packets,StringComparer.Ordinal);
            var clock=Stopwatch.StartNew();int count=0;
            foreach(string file in packets){
                byte[] wire=File.ReadAllBytes(file);last=null;published=0;
                foreach(byte b in wire)feed(b);
                Check(published==1,file+" rejected");
                Check(wire.SequenceEqual((byte[])frame.GetField("Wire").GetValue(last)),file+" out of sync");
                Check((int)frame.GetField("Epoch").GetValue(last)>=0,file+" epoch missing");
                using(var image=(Bitmap)draw.Invoke(last,new object[]{true,null})){
                    Check(image.Width==800 && image.Height==600,file+" wrong resolution");
                    int n=(int)frame.GetField("Fields").GetValue(last);ink+=n;
                    Check(!(bool)frame.GetField("SampledBackdrop").GetValue(last),file+" unsupported background");
                    if(count==0 || count==packets.Length/2 || count==packets.Length-1){
                        string id=new DirectoryInfo(path).Name;
                        if(id=="auto")id=new DirectoryInfo(path).Parent.Name;
                        image.Save("outputs/replays/"+id+"_"+count+".png",ImageFormat.Png);
                    }
                }
                count++;checkedFrames++;
            }
            Check((int)protocol.GetField("Errors").GetValue(parser)==0,path+" corrupt");
            Check((int)protocol.GetField("Dropped").GetValue(parser)==0,path+" old");
            Console.WriteLine("PASS {0} frames on {1}, {2} ms (includes loading files and PNG export)",count,path,clock.ElapsedMilliseconds);
        }
        Check(checkedFrames>0,"No recordings");
        Console.WriteLine("PASS {0} real packets, {1} characters, no unexpected rejection, each delivery identical to source wire",checkedFrames,ink);
    }
}
