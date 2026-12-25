// Exercise the shipped EXE through its real USB worker, timer and OnPaint.
// The form stays invisible and never receives physical keyboard or mouse focus.
using System;
using System.Reflection;
using System.Windows.Forms;
using System.Diagnostics;
using System.Globalization;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Threading;
class Win9 {
    const BindingFlags F=BindingFlags.Public|BindingFlags.NonPublic|BindingFlags.Instance;
    static object Field(object o,string s){return o.GetType().GetField(s,F).GetValue(o);}
    static int N(object o,string s){return (int)Field(o,s);}
    static Form form;
    static object link;
    static MethodInfo send,paint,save;
    static string root;
    static Bitmap canvas;
    static Graphics g;
    static object current,shown;
    static int changed;
    static StreamWriter csv;
    static Stopwatch clock=Stopwatch.StartNew();
    static bool seen;
    static void Assert(bool ok,string msg){if(!ok)throw new InvalidDataException(msg);}
    static void Report(int op,int value){
        Assert(seen,"no verified session");
        send.Invoke(link,new object[]{op,value});
    }
    static void Tick(object sender,EventArgs e){
        var f=Field(form,"current");
        if(f==null || f==current || Field(form,"scene")==null)return;
        g.Clear(form.BackColor);
        paint.Invoke(form,new object[]{new PaintEventArgs(g,form.ClientRectangle)});
        if(shown!=null && N(shown,"Epoch")!=N(f,"Epoch"))changed++;
        shown=current=f;
    }
    static void Sleep(int ms){
        long t=clock.ElapsedMilliseconds+ms;
        do {Application.DoEvents();Thread.Sleep(1);}while(clock.ElapsedMilliseconds<t);
    }
    static void Wait(int led,int mask=65535){
        long stop=clock.ElapsedMilliseconds+5400;
        while(clock.ElapsedMilliseconds<stop){
            Sleep(14);
            if(current!=null && (bool)Field(link,"Live") && (bool)Field(current,"Native")
                && (N(current,"Status")&200)==8 && (N(current,"Led")&mask)==led){
                seen=true;return;
            }
        }
        throw new Exception("Expected "+led.ToString("X4")+" last "+
            (current==null?"none":N(current,"Led").ToString("X4"))+" "+Field(link,"Note"));
    }
    static void Tap(int key){
        Report(49,key);Sleep(50);Report(50,key);Sleep(55);
    }
    static void Measure(string name,int led,int mask=65535,bool rotate=false){
        Wait(led,mask);
        if(rotate)Report(49,244);
        Sleep(690);
        int count=N(link,"Total"),a=N(form,"painted"),b=changed,lost=N(link,"Lost");
        var t=clock.Elapsed;
        long next=0;
        while((clock.Elapsed-t).TotalSeconds<5.0){
            Sleep(8);
            Assert(current!=null && (N(current,"Led")&mask)==led && (bool)Field(current,"Native"),"page "+name);
            Assert((bool)Field(link,"Live") && N(link,"Bad")==0 && (N(current,"Status")&192)==0,"link "+name);
            if(clock.ElapsedMilliseconds>=next){Report(51,0);next=clock.ElapsedMilliseconds+140;}
        }
        double s=(clock.Elapsed-t).TotalSeconds;
        int rx=N(link,"Total")-count,draw=N(form,"painted")-a,fresh=changed-b;
        csv.WriteLine("{0},{1:F4},{2},{3},{4},{5:F2},{6:F2},{7:F2},{8},{9}",name,s,rx,draw,fresh,rx/s,draw/s,fresh/s,N(link,"Bad"),N(link,"Lost")-lost);
        canvas.Save(Path.Combine(root,name+".png"),ImageFormat.Png);
        save.Invoke(null,new object[]{Path.Combine(root,name+".pkt"),current});
        Assert(draw/s>=20.0,"draw rate "+name);
        if(rotate)Report(50,244);
    }
    [STAThread]
    static int Main(string[] args){
        Thread.CurrentThread.CurrentCulture=CultureInfo.InvariantCulture;
        Application.EnableVisualStyles();
        root=Path.GetFullPath(args[0]);
        if(Directory.Exists(root))throw new IOException("new directory required");
        Directory.CreateDirectory(root);
        var assembly=Assembly.LoadFrom(Path.GetFullPath("viewer/NexysView.exe"));
        var type=assembly.GetType("Nexys.Window",true);
        form=(Form)Activator.CreateInstance(type,new object[]{null,false});
        link=Field(form,"link");
        send=link.GetType().GetMethod("Send",F);
        paint=type.GetMethod("OnPaint",F);
        save=assembly.GetType("Nexys.NativePacket",true).GetMethod("Save");
        try{
            form.ClientSize=new Size(832,710);
            using(canvas=new Bitmap(832,710))
            using(g=Graphics.FromImage(canvas))
            using(csv=new StreamWriter(Path.Combine(root,"results.csv")){AutoFlush=true}){
                csv.WriteLine("scene,seconds,received,painted,epoch_updates,rx_hz,paint_hz,epoch_hz,bad,skips");
                var timer=(System.Windows.Forms.Timer)Field(form,"timer");
                timer.Tick+=Tick;
                Wait(0x340);Report(55,0);Sleep(350);
                Measure("desktop",0x340);
                Tap(62);Measure("monitor",0x980);Tap(118);Wait(0x340);
                Tap(22);Wait(0x1000);Tap(90);Measure("turn",0x1100,0xff00,true);
                Tap(118);Wait(0x1000);Tap(118);Wait(0x340);
                Tap(38);Wait(0x600,0xfff0);
                Tap(37);Measure("fire",0x640);Tap(118);Wait(0x603);
                Tap(46);Measure("water",0x650);Tap(118);Wait(0x604);
                Tap(118);Wait(0x342);Tap(29);Wait(0x340);
                timer.Stop();timer.Tick-=Tick;
                Console.WriteLine("PASS WinForms live 800x600, 5 offscreen GDI scenes, CRC="+N(link,"Bad"));
            }
            return 0;
        }catch(Exception ex){Console.WriteLine(ex);return 1;}
        finally{
            if(seen)Report(52,0);
            link.GetType().GetMethod("Stop",F).Invoke(link,null);
            form.Dispose();
        }
    }
}
