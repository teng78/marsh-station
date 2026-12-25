using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Windows.Forms;
using System.Runtime.InteropServices;
namespace Nexys {
partial class Window:Form,IMessageFilter {
    [DllImport("user32.dll")]static extern bool SetProcessDPIAware();
    [STAThread] static void Main(string[] args){
        SetProcessDPIAware();
        Application.EnableVisualStyles();
        if(args.Length==2 && args[0]=="--sweep"){
            try{Sweep(args[1]);}catch(Exception ex){File.WriteAllText(Path.Combine(args[1],"failure.txt"),ex.ToString());Environment.ExitCode=1;}
            return;
        }
        if(args.Length==2 && args[0]=="--selftest"){
            try{SelfTest(args[1]);}catch(Exception ex){File.WriteAllText(Path.Combine(args[1],"failure.txt"),ex.ToString());Environment.ExitCode=1;}
            return;
        }
        if(args.Length==2 && args[0]=="--live-score"){Verify.LiveScores(args[1]);return;}
        if(args.Length==3 && args[0]=="--scores"){Verify.Scores(args[1],args[2]);return;}
        if(args.Length==3 && args[0]=="--bands"){Verify.Bands(args[1],args[2]);return;}
        if(args.Length==2 && args[0]=="--check"){Verify.Run(args[1]);return;}
        if(args.Length==2 && args[0]=="--wire8"){
            try{Check8(args[1]);}catch(Exception ex){File.WriteAllText(Path.Combine(args[1],"failure.txt"),ex.ToString());Environment.ExitCode=1;}
            return;
        }
        if(args.Length==2 && args[0]=="--sample"){
            try{
                var f=NativePacket.Load(args[1]);
                if(!f.Native)throw new InvalidDataException("native graph required");
                File.WriteAllBytes(args[1]+".rgb332",f.Preview());
            }catch(Exception){Environment.ExitCode=1;}
            return;
        }
        if(args.Length==2 && (args[0]=="--decode" || args[0]=="--assist" || args[0]=="--native")){
            int count=0;
            foreach(string packet in Directory.GetFiles(args[1],"*.pkt")){
                try{
                    var f=NativePacket.Load(packet);
                    if(args[0]=="--native"){
                        if(!f.Native)throw new InvalidDataException("NXV3 required");
                        using(var frame=f.Draw(true))frame.Save(Path.ChangeExtension(packet,".native.png"),ImageFormat.Png);
                        count++;continue;
                    }
                    if(f.Page<2 && (f.PC>>8)==0xfe8200)continue;
                    bool assist=args[0]=="--assist";
                    using(var frame=f.Draw(assist))frame.Save(Path.ChangeExtension(packet,assist?".ui.png":".png"),ImageFormat.Png);
                    count++;
                }catch(Exception ex){File.WriteAllText(packet+".err",ex.ToString());Environment.ExitCode=1;}
            }
            if(count==0)Environment.ExitCode=1;
            return;
        }
        Application.Run(new Window(args.Length>0?args[0]:null));
    }
    static readonly Dictionary<Keys,int> map=KeysSet();
    static Dictionary<Keys,int> KeysSet(){
        var result=new Dictionary<Keys,int>();
        const string chars="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
        int[] a={28,50,33,35,36,43,52,51,67,59,66,75,58,49,68,77,21,45,27,44,60,42,29,34,53,26,69,22,30,38,37,46,54,61,62,70};
        for(int i=0;i<chars.Length;i++)result[(Keys)chars[i]]=a[i];
        for(int i=0;i<10;i++)result[Keys.NumPad0+i]=a[i+26];
        Keys[] b={Keys.Space,Keys.Return,Keys.Escape,Keys.Back,Keys.Tab,Keys.Left,Keys.Up,Keys.Right,Keys.Down,
          Keys.ShiftKey,Keys.OemMinus,Keys.Oemplus,Keys.Oemcomma,Keys.OemPeriod,Keys.OemQuestion,
          Keys.OemSemicolon,Keys.OemQuotes,Keys.OemOpenBrackets,Keys.OemCloseBrackets,Keys.OemPipe,Keys.Oemtilde};
        int[] c={41,90,118,102,13,235,245,244,242,18,78,85,65,73,74,76,82,84,91,93,14};
        for(int i=0;i<b.Length;i++)result[b[i]]=c[i];
        result[Keys.Delete]=241;result[Keys.Add]=85;result[Keys.Subtract]=78;
        result[Keys.Multiply]=62;result[Keys.Divide]=74;result[Keys.Decimal]=73;result[Keys.CapsLock]=88;
        return result;
    }
    Link link=new Link();
    readonly ScoreStrip scores;
    HashSet<int> held=new HashSet<int>();
    Timer timer=new Timer{Interval=12};
    bool keyboard=true,full,focused,mouseTest,captured,assist=true,nativeStill,redraw,supportsRaw;
    int buttons;
    Point PointerCenter {get{return PointToScreen(new Point(ClientSize.Width/2,ClientSize.Height/2));}}
    void MouseReport(int dx,int dy){
        if(!mouseTest || !keyboard || !focused || !link.Live)return;
        int sendButtons=buttons;
        if(TourStep(current)!=0){dx=dy=0;sendButtons&=2;}
        if(dx!=0 || dy!=0 || sendButtons!=0)InvalidateLabCapture();
        dx=Math.Max(-255,Math.Min(255,dx));dy=Math.Max(-255,Math.Min(255,dy));
        link.Send(54,8|sendButtons|(dx<0?16:0)|(dy<0?32:0));
        link.Send(54,dx&255);link.Send(54,dy&255);
    }
    void Pointer(bool enable){
        if(enable==captured)return;
        if(enable){Cursor.Position=PointerCenter;Cursor.Hide();captured=true;buttons=0;MouseReport(0,0);}
        else {Cursor.Show();captured=false;buttons=0;}
    }
    void SelectTest(){
        if(link.Live && TourStep(current)!=0){Message("请先退出演示，再按 F9 切换键鼠");return;}
        if(!link.Live || current==null || current.Page!=0 || current.Led<0x340 || current.Led>0x344){
            Message("请先回到桌面再用 F9 切换测试设备");return;
        }
        Release();mouseTest=!mouseTest;keyboard=true;
        link.Send(mouseTest?53:55,0);
        Message(mouseTest?"串口鼠标测试   F8 释放指针   F9 切回键盘":
            current.Led==0x344?"已切换到键盘    请先按方向键选择，或按数字直接打开":"串口键盘测试   F9 切到鼠标");
    }
    Rectangle bounds,kbd,photo,expand;
    FormWindowState previous;
    string notice="";
    DateTime until,mark=DateTime.UtcNow,ping;
    int lastCount,painted,lastPainted;
    Frame presented;
    double fps,paintFps;
    Frame current;
    Bitmap scene;
    Color ink=Color.FromArgb(225,233,245),muted=Color.FromArgb(154,173,195),aqua=Color.FromArgb(88,226,193);
    Font title=new Font("Segoe UI",16,FontStyle.Bold,GraphicsUnit.Pixel),main=new Font("Microsoft YaHei UI",13,GraphicsUnit.Pixel),mono=new Font("Consolas",14,GraphicsUnit.Pixel);
    public Window(string capture,bool offline=false){
        Text="Nexys View   ·   R12   ·   800×600   ·   显示 / 收包 fps";
        scores=new ScoreStrip(b=>{if(b!=0)link.Send(51,0);link.Send(56,b);});
        BackColor=Color.FromArgb(13,18,27);DoubleBuffered=true;ResizeRedraw=true;
        MinimumSize=new Size(692,540);StartPosition=FormStartPosition.CenterScreen;
        // Leave exactly 800 x 600 for native pixels on a normal desktop.
        int h=Math.Min(710,Screen.PrimaryScreen.WorkingArea.Height-48);
        ClientSize=new Size(Math.Max(780,(h-110)*4/3+32),h);
        if(offline)return;
        Application.AddMessageFilter(this);
        Activated+=(s,e)=>{focused=true;Invalidate();};
        Deactivate+=(s,e)=>{focused=false;Release();Invalidate();};
        FormClosing+=(s,e)=>{Release();link.Stop();Application.RemoveMessageFilter(this);};
        FormClosed+=(s,e)=>{if(scene!=null)scene.Dispose();timer.Dispose();title.Dispose();main.Dispose();mono.Dispose();};
        link.Start();
        timer.Tick+=(s,e)=>{
            DateTime now=DateTime.UtcNow;
            if((now-mark).TotalSeconds>=1){
                paintFps=(painted-lastPainted)/(now-mark).TotalSeconds;lastPainted=painted;
                fps=(link.Total-lastCount)/(now-mark).TotalSeconds;lastCount=link.Total;mark=now;
                if(capture!=null && link.Live && current!=null && fps>=2){
                    using(var bmp=new Bitmap(Width,Height)){DrawToBitmap(bmp,new Rectangle(0,0,Width,Height));bmp.Save(capture,ImageFormat.Png);}
                    Close();return;
                }
                Invalidate();
            }
            if(!link.Live){supportsRaw=false;if(part!=0)EndScan();current=null;if(scene!=null){scene.Dispose();scene=null;}held.Clear();nativeStill=false;ammunition=-1;Invalidate();}
            Pointer(link.Live && focused && keyboard && mouseTest && WindowState!=FormWindowState.Minimized);
            if(captured){
                Point pt=Cursor.Position,mid=PointerCenter;
                if(pt!=mid){MouseReport(pt.X-mid.X,mid.Y-pt.Y);Cursor.Position=mid;}
            }
            if(link.Live && focused && keyboard && now>=ping){link.Send(mouseTest || held.Count!=0?51:52,0);ping=now.AddMilliseconds(150);
                if(part==0 && supportsRaw && !assist)link.Send(56,51);}
            var f=link.Latest;
            bool allowStrip=f!=null && !supportsRaw && f.Commands==null && link.Live && assist && keyboard && part==0 && !nativeStill;
            if(!allowStrip)scores.Clear();else scores.Tick(now);
            if(part!=0 && now>=limit){EndScan();Message("回传超时。请检查 USB 测试模式");}
            if((current!=f || redraw) && f!=null){
                redraw=false;
                if(current==null || f.Page!=current.Page || f.Led!=current.Led)entered=now;
                // If a previous process died during an F7/F10 transfer, clear only
                // the passive diagnostic selector on the first verified raw frame.
                if(current==null && f.DDR && f.Page<2 && f.Commands==null &&
                   (f.Status&0xc8)==8 && assist && keyboard)link.Send(56,0);
                current=f;
                if(f.Native)supportsRaw=true;
                if(allowStrip)scores.Receive(f,now);
                if(f.Page==1 && (f.Seq&3)==1)ammunition=f.Meta>>11;
                if(f.Page!=1 || (f.Led>>8)==16)ammunition=-1;
                if(f.Page!=1 && f.Page!=0 || (f.PC>>8)!=0xfe8200){
                   if((f.Page!=1 && !LabStill(f)) || f.Led!=armed || (nativeStill && f.Page==0 && !StillMatches(f)))nativeStill=false;
                   if(!nativeStill){if(scene!=null)scene.Dispose();scene=f.Draw(assist && !(supportsRaw && f.Commands==null && f.Page<2),allowStrip?scores:null);}
                }
                Scan(f);Invalidate();
            }
        };
        timer.Start();
    }
    int ammunition=-1, part,armed;
    DateTime limit,entered;
    byte[] lo=new byte[480000],hi=new byte[480000];
    byte[] stillPreview;
    bool StillMatches(Frame f){
        if(stillPreview==null || stillPreview.Length!=f.Preview().Length)return false;
        for(int i=0;i<f.Data.Length;i++)if(stillPreview[i]!=f.Data[i])return false;
        return true;
    }
    void InvalidateLabCapture(){
        if(current==null || current.Page!=0 || (current.Led>>8)!=6)return;
        if(part!=0)EndScan();
        if(nativeStill){nativeStill=false;redraw=true;}
    }
    void EndScan(){part=0;link.Send(56,0);}
    static bool LabStill(Frame f){
        if(f==null || f.Page!=0)return false;
        int n=f.Led;
        return (n>=0x611 && n<=0x661 && (n&15)==1) || n==0x612 || n==0x622 || n==0x632;
    }
    void BeginScan(){
        if(part!=0){EndScan();Message("已取消原生抓取");return;}
        if(TourStep(current)!=0){Message("自动演示正在运行，可用 F12 保存当前画面");return;}
        int mode=current==null?0:current.Led>>8;
        if(!link.Live || current==null || (!LabStill(current) && (current.Page!=1 || (mode!=18 && mode!=20 && mode!=21))) || !keyboard){
            Message("F10 适用于暂停或结算静止页，需要启用 USB 测试输入");return;
        }
        if(!LabStill(current) && mode!=18 && (DateTime.UtcNow-entered).TotalSeconds<7.2){
            Message("结算动画尚未结束，请等统计页稳定后再按 F10");return;
        }
        assist=true;link.Send(51,0);
        scores.Clear();armed=current.Led;part=1;NextBand();
    }
    void NextBand(){
        link.Send(56,part);limit=DateTime.UtcNow.AddSeconds(2);
        Message("原生回传   "+part+" / 50     再按 F10 取消");
    }
    void Scan(Frame f){
        if(part==0)return;
        if((f.Page!=1 && !LabStill(f)) || f.Led!=armed){EndScan();Message("画面已切换，取消抓取");return;}
        if(part<=50){
            if(f.PC!=0xfe820000u+part)return;
            Buffer.BlockCopy(f.Data,0,part<=25?lo:hi,((part-1)%25)*19200,19200);
            if(++part<=50){NextBand();return;}
            link.Send(56,0);limit=DateTime.UtcNow.AddSeconds(2);return;
        }
        if((f.PC>>8)==0xfe8200)return;
        part=0;
        Bitmap bmp=Restore(lo,hi,f.Preview());
        if(bmp==null){Message("静帧与最新采样不一致，请保持画面静止后再试");return;}
        if(scene!=null)scene.Dispose();
        scene=bmp;stillPreview=f.Data;nativeStill=true;Photo();
    }
    internal static Bitmap Restore(byte[] lo,byte[] hi,byte[] preview){
        int[] colors=new int[480000];
        for(int i=0;i<colors.Length;i++){
            if(hi[i]>15)return null;
            colors[i]=(hi[i]<<16|(lo[i]>>4)<<8|(lo[i]&15))*17;
        }
        for(int y=2,k=0;y<600;y+=5)for(int x=2;x<800;x+=5,k++){
            int i=y*800+x;
            if(preview[k]!=((hi[i]>>1<<5)|((lo[i]>>5)<<2)|((lo[i]>>2)&3)))return null;
        }
        var bmp=new Bitmap(800,600,PixelFormat.Format32bppRgb);
        var bits=bmp.LockBits(new Rectangle(0,0,800,600),ImageLockMode.WriteOnly,bmp.PixelFormat);
        Marshal.Copy(colors,0,bits.Scan0,colors.Length);bmp.UnlockBits(bits);
        return bmp;
    }
    void Release(){scores.Clear();if(part!=0)EndScan();if(supportsRaw && !assist)link.Send(56,0);held.Clear();buttons=0;if(captured)MouseReport(0,0);Pointer(false);link.Send(52,0);}
    void Message(string s){notice=s;until=DateTime.UtcNow.AddSeconds(3);Invalidate();}
    void Toggle(){Release();keyboard=!keyboard;Invalidate();}
    void Full(){
        if(!full){
            previous=WindowState;WindowState=FormWindowState.Normal;bounds=Bounds;
            FormBorderStyle=FormBorderStyle.None;Bounds=Screen.FromControl(this).Bounds;
        }else{FormBorderStyle=FormBorderStyle.Sizable;Bounds=bounds;WindowState=previous;}
        full=!full;Invalidate();
    }
    void Photo(){
        if(scene==null || !link.Live){Message("尚未收到完整画面");return;}
        try{
            string dir=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyPictures),"NexysView");
            Directory.CreateDirectory(dir);
            string name=DateTime.Now.ToString("yyyyMMdd_HHmmss_fff")+".png";
            scene.Save(Path.Combine(dir,name),ImageFormat.Png);Message("已保存到 图片 / NexysView / "+name);
        }catch(Exception ex){Message(ex.Message);}
    }
    public bool PreFilterMessage(ref Message m){
        if(!focused || ActiveForm!=this)return false;
        bool down=m.Msg==256,up=m.Msg==257;
        if(!down&&!up)return false;
        Keys k=(Keys)(int)m.WParam;
        if((ModifierKeys&(Keys.Control|Keys.Alt))!=0 || k==Keys.LWin || k==Keys.RWin){if(held.Count!=0)Release();return false;}
        bool repeat=(m.LParam.ToInt64()&0x40000000)!=0;
        if(k==Keys.F7){
            if(down && !repeat && part==0){
                if(nativeStill){nativeStill=false;assist=false;}
                else assist=!assist;
                if(supportsRaw && keyboard)link.Send(56,assist?0:51);
                Message(supportsRaw?(assist?"800×600 同帧重建   F7 检查低清采样":"160×120 中心采样   F7 恢复实时高清"):
                    assist?"文字增强已开启   F7 切换原始低清":"原始低清 USB 采样   F7 恢复文字增强");
                redraw=true;
            }
            return true;
        }
        if(k==Keys.F10){if(down && !repeat)BeginScan();return true;}
        if(k==Keys.F9){if(down && !repeat)SelectTest();return true;}
        if(k==Keys.F8 || k==Keys.F11 || k==Keys.F12){
            if(down&&!repeat){if(k==Keys.F8)Toggle();else if(k==Keys.F11)Full();else Photo();}return true;
        }
        int id;
        if(mouseTest || !keyboard || !link.Live || !map.TryGetValue(k,out id))return false;
        // Preserve releases for keys held when the board entered a tour.
        if(down && k!=Keys.Escape && TourStep(current)!=0)return true;
        if(down && !repeat && held.Add(id)){
            InvalidateLabCapture();
            // Encode keypad + and * as the PS/2 chords supported by keyboard_ascii.
            bool shifted=(k==Keys.Add || k==Keys.Multiply) && !held.Contains(18);
            if(shifted)link.Send(49,18);
            link.Send(49,id);
            if(shifted)link.Send(50,18);
        }
        if(up && held.Remove(id))link.Send(50,id);
        return true;
    }
    static int Btn(MouseButtons b){return b==MouseButtons.Left?1:b==MouseButtons.Right?2:b==MouseButtons.Middle?4:0;}
    protected override void OnMouseUp(MouseEventArgs e){
        if(captured){buttons&=~Btn(e.Button);MouseReport(0,0);}
    }
    protected override void OnMouseDown(MouseEventArgs e){
        if(captured){buttons|=Btn(e.Button);MouseReport(0,0);return;}
        if(e.Button!=MouseButtons.Left)return;
        if(!full && kbd.Contains(e.Location))Toggle();
        else if(!full && photo.Contains(e.Location))Photo();
        else if((!full && expand.Contains(e.Location)) || e.Clicks==2)Full();
    }
    void Label(Graphics g,string t,Font f,Color c,int x,int y){
        TextRenderer.DrawText(g,t,f,new Point(x,y),c,TextFormatFlags.NoPadding|TextFormatFlags.NoPrefix);
    }
    Rectangle Button(Graphics g,string t,int x,int w,bool active){
        var r=new Rectangle(x,10,w,30);
        using(var b=new SolidBrush(active?Color.FromArgb(24,65,66):Color.FromArgb(34,45,61)))g.FillRectangle(b,r);
        TextRenderer.DrawText(g,t,main,r,active?aqua:ink,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter);
        return r;
    }
    // Match the FPGA's own labels in this frame. No host timeline or
    // persistent "demo" flag can survive a dropped frame, reset or mode exit.
    static bool TextRun(int[] ops,int i,int x,int y,int scale,int chars){
        return (ops[i]&3)==1 && (ops[i+1]&0x07ff07ff)==(y<<16|x) &&
            (ops[i+2]&0x03ff03ff)==(scale*7<<16|scale*6*chars);
    }
    static readonly int[] tourFont=Frame.Read("field_font.hex");
    // F7's raw probe has no drawing commands. Check the complete footprint
    // of the exact string using the board's 5x5 centre sample and RGB332.
    static bool SampledLabel(Frame f,int x,int y,int scale,string text,int ink,int background=0){
        if(!f.DDR || f.Commands!=null || f.Data==null || f.Data.Length!=19200 || (f.PC>>8)==0xfe8200)return false;
        int rate=(256+scale/2)/scale,code=(ink>>4&224)|(ink>>3&28)|(ink>>2&3);
        for(int j=(y+2)/5;j*5+2<y+scale*7;j++)
            for(int i=(x+2)/5;i*5+2<x+scale*6*text.Length;i++){
                int u=(i*5+2-x)*rate>>8,v=(j*5+2-y)*rate>>8;
                bool on=(tourFont[8*text[u/6]+v]&(16>>(u%6)))!=0;
                if(f.Data[j*160+i]!=(on?code:background))return false;
            }
        return true;
    }
    static bool LabelAt(Frame f,int x,int y,int scale,string text,int ink,int background=0){
        if(!f.Native)return SampledLabel(f,x,y,scale,text,ink,background);
        int[] ops=f.Commands;
        if(ops==null)return false;
        int words=(text.Length+3)/4;
        for(int i=ops.Length-words*4;i>=0;i-=4){
            int j=0;
            for(;j<text.Length;j+=4){
                int n=Math.Min(4,text.Length-j),arg=0;
                if(!TextRun(ops,i+j,x+j*6*scale,y,scale,n))break;
                for(int k=0;k<n;k++)arg|=text[j+k]<<(8*k);
                if(ops[i+j+3]!=arg)break;
            }
            if(j>=text.Length)return true;
        }
        return false;
    }
    static bool TourDesktop(Frame f){
        return f.Page==0 && f.Led>=0x340 && f.Led<=0x344 && LabelAt(f,68,14,3,"R12",0xffe);
    }
    static readonly string[] tourNames={"","动态桌面","CPU 自检","终端","文件管理","文本编辑","计算器",
        "C 实验室","排序","斐波那契","Hello","火焰","水波","星空","经典 C 程序","设置","图库","REED RUN","系统监视"};
    // A negative step denotes LOOP. Text pages share the same header in both modes.
    static int TourStep(Frame f){
        if(f==null || !f.DDR)return 0;
        if(f.Page==2 || f.Page==3){
            const string tag="LIVE TOUR";
            int pos=f.Page==2?0:26*80+6;
            int step=f.Page==2?(f.Led>=0xc10 && f.Led<=0xc15?3:0):
                (f.Led>>8)==5?2:(f.Led>>8)==4?14:0;
            if(step==0 || f.Data==null || f.Data.Length<pos+tag.Length)return 0;
            for(int i=0;i<tag.Length;i++)if(f.Data[pos+i]!=tag[i])return 0;
            return step;
        }
        if(f.Page>1)return 0;
        if(f.Native && f.Commands!=null){
            int[] ops=f.Commands;
            for(int i=ops.Length-12;i>=0;i-=4){
                // The 5-byte counter at (73,574) spans two drawing commands.
                if(!TextRun(ops,i,16,574,2,4) || !TextRun(ops,i+4,73,574,2,4) ||
                   !TextRun(ops,i+8,121,574,2,1) || ops[i+11]!='8')continue;
                int p=ops[i+7],a=(p&255)-'0',b=(p>>8&255)-'0',step=10*a+b;
                if((p>>16)!=0x312f || a<0 || b<0 || b>9 || step<1 || step>18)continue;
                if(ops[i+3]==0x52554f54)return step; // TOUR
                if(ops[i+3]==0x504f4f4c)return -step; // LOOP
            }
        }else{
            // The low-resolution digits can alias. Use the LED only after
            // independently matching the complete TOUR/LOOP marker.
            int led=f.Led>>4;
            int step=f.Page==1?17:led>=0x60 && led<=0x66?7+led-0x60:
                led>=0x95 && led<=0x97?4+led-0x95:led==0x98?18:
                led==0x99?15:led==0x9a?16:led==0xb0?1:0;
            if(SampledLabel(f,16,574,2,"TOUR",0x5db))return step;
            if(SampledLabel(f,16,574,2,"LOOP",0xfd8))return -step;
        }
        return f.Page==0 && f.Led>=0xb00 && f.Led<=0xb04?1:0;
    }
    protected override void OnPaint(PaintEventArgs e){
        var g=e.Graphics;int w=ClientSize.Width,h=ClientSize.Height;
        bool live=link.Live && scene!=null;
        if(!full){
            Label(g,"NEXYS  /  VIEW",title,ink,16,14);
            Label(g,live?"●  "+link.Port+"   "+paintFps.ToString("0")+" / "+fps.ToString("0")+" fps":"○  "+link.Port+"   等待信号",main,live?aqua:muted,174,16);
            if(w>=810)Label(g,nativeStill?"800×600 原生静帧":assist?(live && current.Native?"F7  800×600 同帧":live && current.Commands!=null?"F7  板端文字":"F7  文字增强"):live && current.Native?"F7  同帧缩图":"F7  原始低清",main,assist?aqua:muted,341,16);
            kbd=Button(g,!keyboard?"输入关闭  F8":mouseTest?"测试鼠标  F8":"测试键盘  F8",w-328,112,keyboard&&focused&&live);
            photo=Button(g,"截图  F12",w-208,92,false);expand=Button(g,"全屏  F11",w-108,92,false);
        }
        int scale=Math.Min((w-(full?0:32))/4,(h-(full?0:110))/3);
        var rect=new Rectangle((w-4*scale)/2,(h-3*scale)/2-(full?0:4),4*scale,3*scale);
        g.FillRectangle(Brushes.Black,rect);
        string page="启动中",hint="连接开发板后，窗口将自动接收画面";
        if(live){
            g.InterpolationMode=InterpolationMode.NearestNeighbor;g.PixelOffsetMode=PixelOffsetMode.Half;
            g.DrawImage(scene,rect,0,0,scene.Width,scene.Height,GraphicsUnit.Pixel);
            if(presented!=current && part==0 && !nativeStill){painted++;presented=current;}
            page=current.Page==0?"桌面":current.Page==1?"REED RUN":current.Page==2?"S2 SHELL":(current.Led&0xf00)==1280?"SYSTEM / CPU":"C PROGRAMS";
            hint=new[]{"方向键 / WASD 选择    1 – 4 主应用    5 – 0 工具栏    F9 测试鼠标","Enter 开始    方向键转向    按住空格连发    R 换弹    P 暂停    Esc 返回","ls /programs    cat /programs/sort.c    run sort.c    game    cd .. 上级    exit 返回","按页面提示运行程序    Esc 返回桌面"}[current.Page];
            if(mouseTest)hint=current.Page==1?"左键开始或开火   右键换弹或返回   中键暂停   F8 释放指针":"移动选择   左键进入   右键返回   F8 释放指针   桌面 F9 切键盘";
            if(current.Page==0 && current.Led>=832 && current.Led<836)
               page+="   /   "+new[]{"REED RUN","S2 SHELL","C PROGRAMS","SYSTEM / CPU"}[current.Led-832];
            if(current.Page==0 && current.Led>=0x950 && current.Led<0x9b0){
                int app=(current.Led-0x950)>>4,dialog=current.Led&15;
                page=new[]{"文件管理","文本编辑","计算器","系统监视","设置","图库"}[app];
                hint=mouseTest?"左键选择    右键返回    底栏切换应用    F8 释放指针":
                    new[]{"↑↓ 选择   Enter 打开   退格 上级   M 建目录   N 新建   C 复制   D 删除   Esc 返回",
                      "方向键 移动光标    Enter 换行    退格 删除    Esc 保存或返回",
                      "数字与四则运算    Enter 等号    N 取反    C 清空    Esc 返回",
                      "←→ 或 Enter 切换负载、缓存、帧率曲线    Esc 返回桌面",
                      "↑↓ 选择    ←→ 调整    Esc 返回桌面",
                      "←→ 翻图    Enter 缩放    F 镜像    Esc 返回桌面"}[app];
                // Files uses the same LED for the browser and the read-only source reader.
                // Its background is NAVY (0x123), sampled as RGB332 code 4.
                if(app==0 && dialog==0){
                    if(LabelAt(current,607,99,2,"READ ONLY",0xfd8,4)){
                        page+="   /   C 源码（只读）";
                        hint=mouseTest?"点 UP / DOWN 翻阅    右键返回文件列表":"↑↓ 滚动源码    Esc 返回文件列表";
                    }else if(LabelAt(current,545,282,2,"READ ONLY",0xacf,4)){
                        page+="   /   /programs（只读）";
                        hint=mouseTest?"点选文件    RUN 运行    SOURCE 看源码    DEL 上级    右键返回":
                            "↑↓ 选择    Enter 运行    V 看源码    退格 上级    Esc 返回";
                    }else if(!mouseTest)
                        hint="↑↓ 选择    Enter 打开    退格 上级    M 建目录    N 新建    C 复制    D 删除    Esc 返回";
                }
                if(!mouseTest && dialog>0)hint=dialog==6?"Enter 保存    D 放弃    Esc 取消":
                    dialog==4?"Enter 确认删除    Esc 取消":"输入名称    Enter 确认    Esc 取消";
            }
            if(current.Page==0 && (current.Led>>8)==6){
                int mode=(current.Led>>4)&15;
                string[] names={"LAB","SORT LAB","FIBONACCI","HELLO","FIRE","WATER","STARS","SORT LAB","FIBONACCI"};
                page="C PROGRAMS   /   "+names[mode<=8?mode:0];
                if(mode==7 || mode==8)
                    hint=mouseTest?"屏幕键盘输入    NEXT 分隔    RUN 确认    右键取消":"输入数字    空格或逗号分隔    C 清空    Enter 确认    Esc 取消";
                else if(mode>=1 && mode<=6){
                    if(mode<4)hint=mouseTest?"点画面单步    点 RATE 调速    底栏控制    右键返回":"空格 暂停    → 单步    +/- 调速    R 重播    "+(mode<=2?"E 编辑    ":"")+"Esc 返回";
                    else hint=mouseTest?"点击 - / + 调参    底栏暂停、重播、恢复默认    右键返回":"↑↓ 选参数    ←→ 调整    T 默认    R 重播    空格 暂停    Esc 返回";
                    if(LabStill(current))hint="F10 原生抓取    "+hint;
                }else hint=mouseTest?"移动选择    左键进入    右键返回桌面":"方向键 / WASD 选择    Enter 进入    1 – 7 直达    Esc 返回桌面";
            }
            if(current.Page==3 && current.Led>>8==4)
                hint=mouseTest?"左键运行    中键全部运行    右键返回实验室":"1 – 3 运行    R 全部运行    Esc 返回实验室";
            if(current.Page==1){
                int state=current.Led>>8;
                if(state==17)page="W"+((current.Led>>5)&3)+"  /  K "+(current.Led&31)+"  /  "+((current.Led&128)!=0?"换弹":ammunition<0?"…":ammunition+" / 30");
                else if(state==20)page="VICTORY";
                else if(state==21)page="GAME OVER";
                else if(state==18)page="暂停";
                else if(state==16)page="REED RUN   /   READY";
            }
            if(current.Page==1 && current.Led>>8==16)hint=mouseTest?
                "按住中键左右拖调难度，上下拖调灵敏度    左键开始    右键返回    F8 释放指针":
                "←→ 难度    ↑↓ 瞄准灵敏度    Enter 开始    Esc 返回    平放后拨起 SW2 开启倾斜控制";
            if(current.Page==1 && current.Led>>8==18)hint="F10 抓取原生画面到图片文件夹     P 或中键恢复";
            if(current.Page==1 && (current.Led>>8)==20 || current.Page==1 && (current.Led>>8)==21)
                hint=!assist?"F7 开启结算数字增强    Enter 或 Esc 返回":current.Commands!=null?"板端同帧统计    F10 原生静帧    Enter 或 Esc 返回":scores.Failed?"统计回读超时    F7 切换重试    F10 原生静帧":
                     scores.Complete?"板端原生统计    F10 原生静帧    Enter 或 Esc 返回":"正在读取板端统计    Enter 或 Esc 返回";
            if(nativeStill)hint="800×600 原生静帧    F7 返回预览    游戏继续时自动恢复";
            if(assist && current.SampledBackdrop)hint="文字按板端字库显示，透明区域背景为低清采样";
            int tour=TourStep(current);
            if(tour!=0){
                int step=Math.Abs(tour);
                page=(tour<0?"循环演示":"答辩演示")+"   /   "+step+" / 18   "+tourNames[step];
                hint=(step==17?"自动瞄准、开火和换弹，无需按键。":
                    step==3?"使用临时 RAMFS，不读写 Flash。":"由板上 CPU 自动演示。")+
                    "  Esc 或鼠标右键退出，也可再按板上 BTNU";
            }else if(current.Page==0 && current.Led==0xb0f){
                page="答辩演示   /   检查失败";hint="即将返回桌面";
            }else if(current.Page==0 && current.Led==0x344 && !mouseTest){
                hint="请先按方向键选择，或按数字直接打开";
                if(TourDesktop(current))hint+="    T 或 BTNU 演示一轮    L 循环";
            }else if(TourDesktop(current)){
                hint=mouseTest?"点击顶部 T LIVE TOUR 或按 BTNU 演示一轮    F9 切键盘后按 L 循环    F8 释放指针":
                    "T 或 BTNU 演示一轮    L 循环    1–4 主应用    5–0 工具    F9 切鼠标";
            }else if(!keyboard || !focused)hint="";
            if(!keyboard || !focused)hint=(keyboard?"点击窗口恢复控制":"按 F8 恢复输入")+"    "+hint;
        }else TextRenderer.DrawText(g,link.Note,main,rect,muted,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter);
        if(!full){
            Label(g,page,title,aqua,16,h-51);
            if(live && w>=835)Label(g,string.Format(current.DDR?"RX {0:X8}   LED {1:X4}   SPI RD {2}   ERR {3}":"PC {0:X8}   LED {1:X4}   SW {2:X4}   ERR {3}",current.PC,current.Led,current.Switches,link.Bad),mono,muted,w-470,h-50);
            TextRenderer.DrawText(g,DateTime.UtcNow<until?notice:hint,main,new Rectangle(16,h-27,w-32,24),ink,TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding|TextFormatFlags.EndEllipsis|TextFormatFlags.SingleLine);
        }else if(DateTime.UtcNow<until || !keyboard)Label(g,DateTime.UtcNow<until?notice:"输入关闭  F8",main,aqua,10,10);
    }
}
}
