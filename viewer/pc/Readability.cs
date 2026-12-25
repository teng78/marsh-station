using System;
using System.Collections.Generic;
namespace Nexys {
// R2 optional PC text enhancement. Match the actual 5x5 centres before drawing
// each field from the same font, geometry and palette as the R2 firmware.
// The serial data and raw decoder are never modified.
static class Readability {
    const int Deep=0x112,Navy=0x123,White=0xffe,Gold=0xfd8,Jade=0x5db,Foam=0xcef,Coral=0xf86;
    static readonly int[] glyph=Frame.Read("r2_field_font.hex"),icon=Frame.Read("r2_icons.hex"),pal=Frame.Read("r2_palette.hex");
    static int Q(int c){return (c>>9<<5)|((c>>5&7)<<2)|(c>>2&3);}
    static int RGB(int c){return (c>>8)*0x110000+((c>>4)&15)*0x1100+(c&15)*17;}
    sealed class Tile {
        public readonly int X,Y,W,H;
        readonly int[] colors;
        public readonly byte[] dots;
        public Tile(int x,int y,int w,int h,int fill) {
            if(x%5!=0||y%5!=0||w%5!=0||h%5!=0||x<0||y<0||x+w>800||y+h>600)throw new ArgumentOutOfRangeException();
            X=x;Y=y;W=w;H=h;colors=new int[w*h];dots=new byte[w*h/25];Box(x,y,w,h,fill);
        }
        public void Box(int x,int y,int w,int h,int c){
            int v=RGB(c);
            for(int j=Math.Max(Y,y);j<Math.Min(y+h,Y+H);j++)
                for(int i=Math.Max(X,x);i<Math.Min(x+w,X+W);i++)colors[(j-Y)*W+i-X]=v;
        }
        // rtl/native.sv advances Q8 coordinates afresh for each four character command.
        public void Text(int x,int y,int z,int c,string s){
            int d=(256+z/2)/z;
            for(int j=0;j<7*z;j++)for(int i=0;i<s.Length*6*z;i++){
                int u=((i%(24*z))*d)>>8,k=(i/(24*z))*4+u/6;
                if(k<s.Length && u%6<5 && (glyph[8*s[k]+(j*d>>8)] & (16>>(u%6)))!=0)
                    Box(x+i,y+j,1,1,c);
            }
        }
        public void Icon(int x,int y,int index){
            for(int j=0;j<76;j++)for(int i=0;i<76;i++){
                int v=icon[index*4096+(j*215>>8)*64+(i*215>>8)];
                if(v!=255)Box(x+i,y+j,1,1,pal[v]);
            }
        }
        public Tile Seal(){
            int k=0;
            for(int j=2;j<H;j+=5)for(int i=2;i<W;i+=5){
                int a=colors[j*W+i];
                dots[k++]=(byte)Q(((a>>20)<<8)|((a>>12&15)<<4)|(a>>4&15));
            }
            return this;
        }
        public int Difference(byte[] src,int limit){
            int n=0,k=0,x0=160*(Y/5)+X/5;
            int left=160,right=0,top=120,bottom=0;
            for(int j=0;j<H/5;j++)for(int i=0;i<W/5;i++){
                if(src[x0+160*j+i]==dots[k++])continue;
                if(++n>limit)return Int32.MaxValue;
                // Permit only a small, localized occlusion from the mouse pointer.
                left=Math.Min(left,i);right=Math.Max(right,i);top=Math.Min(top,j);bottom=Math.Max(bottom,j);
                if(right-left>6||bottom-top>6)return Int32.MaxValue;
            }
            return n;
        }
        public void Apply(int[] rgb,byte[] src,int delta){
            for(int j=0;j<H;j++)Array.Copy(colors,j*W,rgb,(j+Y)*800+X,W);
            if(delta==0)return;
            // Retain every sampled cell the PC cannot account for, including the pointer.
            int k=0;
            for(int j=Y;j<Y+H;j+=5)for(int i=X;i<X+W;i+=5){
                byte v=src[160*(j/5)+i/5];
                if(v==dots[k++])continue;
                int orig=RGB(Frame.SampleColor(v));
                for(int a=0;a<5;a++)for(int b=0;b<5;b++)rgb[(j+a)*800+i+b]=orig;
            }
        }
    }
    sealed class Choice:List<Tile>{
        public bool Paint(int[] rgb,byte[] src,int limit){
            Tile best=null;int score=limit;bool tie=false;
            foreach(Tile t in this){
                int n=t.Difference(src,score);
                if(n>score)continue;
                if(best!=null && n==score){tie=true;continue;}
                best=t;score=n;tie=false;
                if(score==0 && limit>0)break;
            }
            if(best==null||tie)return false;
            best.Apply(rgb,src,score);return true;
        }
    }
    static readonly Choice header=new Choice(),footer=new Choice();
    static readonly Choice[] cards={new Choice(),new Choice(),new Choice(),new Choice()};
    static readonly List<Choice> playing=new List<Choice>(),ready=new List<Choice>(),ending=new List<Choice>();
    static int Center(int mid,int z,string s){return mid-((6*s.Length-1)*z)/2;}
    static readonly List<Choice> lab=new List<Choice>(),sortFields=new List<Choice>(),editFields=new List<Choice>(),termFields=new List<Choice>(),knobFields=new List<Choice>();
    // Only replace text fields whose complete sampled footprint matches.
    // No interpolation, predicted counters, or PC rendering of the model.
    static void Label(int x,int y,int w,int h,int bg,int left,int top,int z,int fg,params string[] words){
        var c=new Choice();
        foreach(string s in words){
            var t=new Tile(x,y,w,h,bg);
            t.Text(left,top,z,fg,s);c.Add(t.Seal());
        }
        lab.Add(c);
    }
    // One unambiguous match per sampled glyph. Multiple possible values
    // (notably for 2x text) are deliberately left at the raw resolution.
    static void Numeric(List<Choice> group,int x,int y,int z,int fg,int bg,int count,string alphabet){
        int t=(y+2)/5*5,b=(y+7*z+2)/5*5;
        for(int i=0;i<count;i++){
            int l=(x+i*6*z+2)/5*5,r=(x+(i+1)*6*z+2)/5*5;
            var c=new Choice();
            foreach(char d in alphabet){
                var tile=new Tile(l,t,r-l,b-t,bg);
                tile.Text(x+i/4*24*z,y,z,fg,new string(' ',i%4)+d);
                tile.Seal();
                if(Array.Exists(tile.dots,v=>v!=Q(bg)))c.Add(tile);
            }
            group.Add(c);
        }
    }
    static void Pad(int x,int y,int w,int h,int bg,int fg,string s,int z){
        int a=(x+4)/5*5,b=(y+4)/5*5;
        Label(a,b,(x+w)/5*5-a,(y+h)/5*5-b,bg,Center(x+w/2,z,s),y+(h-7*z)/2,z,fg,s);
    }
    static void LabLabels(){
        const int mint=0x6ed,grey=0xace,panel=0x124,tile=0x235,gold=0xfc6;
        int[] tones={mint,gold,0xfad,0xf85,0x6cf,0xcaf,0xadf};
        string[] names={"SORT LAB","FIBONACCI","HELLO","FIRE","WATER","STARS","TESTS"};
        string[] notes={"SIGNED ARRAY  /  2-32","EXACT TERMS  /  0-99","TYPE 18 CHARACTERS","WIND  FUEL  COOLING","RAIN  POWER  DAMPING","SPEED  COUNT  SHIMMER","RUN THREE C CHECKS"};
        Label(620,30,140,30,Deep,628,35,3,grey,"S4  04");
        for(int i=0;i<7;i++){
            int y=90+i*62,t=(y+4)/5*5;
            var card=new Choice();
            foreach(bool on in new[]{true,false}){
                var a=new Tile(35,t,335,50,on?White:panel);
                a.Box(42,y+10,35,35,on?Deep:tones[i]);
                a.Text(51,y+17,3,on?mint:Deep,(i+1).ToString());
                a.Text(91,y+5,4,on?Deep:White,names[i]);
                a.Text(92,y+36,2,on?0x346:grey,notes[i]);
                card.Add(a.Seal());
            }
            lab.Add(card);
            Label(415,125,345,45,panel,419,130,4,tones[i],"SELF CHECK","LIVE PREVIEW","LAB PREVIEW");
            Label(415,410,345,40,panel,420,419,3,tones[i],"EDIT ARRAY","CHOOSE TARGET","WORD BY WORD","C / DIAGNOSTICS","LIVE CONTROLS");
            foreach(string a in new[]{"PLAY","PAUSE","DONE"})Pad(32,540,177,48,tones[i],Deep,a,3);
        }
        Label(415,455,345,35,panel,420,466,2,grey,"ENTER TO OPEN TESTS","PREVIEW USES SAVED INPUT","SPACE PAUSES PLAYBACK","T RESTORES DEFAULTS");
        Label(420,215,325,35,Deep,441,224,3,White,"HELLO   FIB   SORT");
        Label(420,275,325,40,Deep,441,285,3,gold,"RUN ALL   /   R");
        Label(420,330,325,30,Deep,441,337,2,grey,"TIMING AND STACK GUARD");
        Label(30,545,735,40,Deep,35,555,3,White,"LEFT OPEN     RIGHT DESKTOP","1-7 OPEN    ENTER RUN    ESC DESKTOP");
        Label(470,25,275,35,Deep,475,32,3,grey,"INPUT / EDIT");
        Label(30,70,600,35,Deep,38,78,3,White,"TARGET N   0 TO 99","2-32 INTEGERS    -999 TO 999");
        Label(35,255,390,35,Deep,38,260,3,0xf76,"EMPTY INPUT","MINUS NEEDS DIGITS","INVALID CHARACTER","EMPTY ITEM","NEED TWO VALUES","MAX 32 VALUES","USE -999 TO 999","USE 0 TO 99","BUFFER FULL / DELETE");
        foreach(int c in new[]{mint,gold})Label(35,255,390,35,Deep,38,260,3,c,"READY");
        string[] keys={"7","8","9","DEL","4","5","6","CLEAR","1","2","3","NEXT","-","0","DEMO","RUN"};
        for(int i=0;i<16;i++){
            int x=35+i%4*185,y=304+i/4*57,z=i%4==3||i==14?3:4;
            foreach(int bg in i==15?new[]{mint,gold,White}:new[]{i%4==3?0x345:tile,White})
                Pad(x,y,175,50,bg,i==15||bg==White?Deep:White,keys[i],z);
        }
        Label(30,545,730,25,Deep,38,552,2,grey,"LEFT TYPE    NEXT SEPARATES    RIGHT CANCEL","ENTER RUN    C CLEAR    T DEMO    ESC CANCEL");
        Label(30,570,730,25,Deep,38,575,2,gold,"TYPE TO REPLACE  /  DEL TO EDIT");
        Label(30,570,730,25,Deep,38,575,2,grey,"SPACE OR COMMA BETWEEN VALUES","UNSIGNED DECIMAL");
        for(int i=0;i<4;i++)foreach(int c in new[]{White,gold})Numeric(editFields,43,127+i*29,3,c,panel,40,"0123456789-, ");
        Numeric(editFields,640,260,3,White,Deep,3,"0123456789");
        Label(530,255,95,35,Deep,538,260,3,grey,"SIZE");
        Pad(218,540,177,48,tile,White,"R REPLAY",3);
        Pad(590,540,177,48,tile,White,"ESC BACK",3);
        foreach(string a in new[]{"T DEFAULT","STEP","E EDIT"})Pad(404,540,177,48,tile,White,a,3);
        string[] pars={"WIND","FUEL","COOLING","DAMPING","RAIN","POWER","SPEED","COUNT","SHIMMER"};
        int[] lo={-1,1,1,0,0,1,1,32,0},hi={1,9,11,4,4,7,4,128,4},def={0,5,6,1,2,5,2,96,2};
        for(int i=0;i<9;i++)foreach(bool focus in new[]{true,false}){
            int y=365+i%3*47,t=(y+4)/5*5,c=focus?tones[3+i/3]:grey,bg=focus?tile:panel;
            var row=new Tile(40,t,455,35,bg);
            row.Text(51,y+10,3,c,pars[i]);
            row.Text(208,y+13,2,grey,"MIN");row.Text(256,y+13,2,White,lo[i].ToString());
            row.Text(302,y+13,2,grey,"MAX");row.Text(350,y+13,2,White,hi[i].ToString());
            row.Text(400,y+13,2,grey,"DEF");row.Text(449,y+13,2,White,def[i].ToString());
            lab.Add(new Choice{row.Seal()});
            if(i<3)Numeric(knobFields,589,y+7,4,White,bg,3,"-0123456789");
        }
        Label(380,500,360,30,Deep,391,507,2,grey,"+/- SPEED    RIGHT STEP");
        Label(185,500,75,30,Deep,194,507,2,grey,"RATE");
        Numeric(editFields,466,260,3,White,Deep,2,"0123456789");
        Label(430,255,30,35,Deep,435,260,3,grey,"N");
        for(int i=0;i<5;i++)foreach(int color in new[]{gold,mint,0x9cf,grey}){
            int y=138+62*i,bg=color==gold?0x432:panel;
            var c=new Choice();
            for(int v=0;v<100;v++){
                var box=new Tile(50,(y-3)/5*5,175,30,bg);
                box.Text(55,y,3,color,"F");box.Text(82,y,3,color,v.ToString());
                if(color!=grey)box.Text(138,y,3,color,color==gold?"NEXT":color==mint?"B":"A");
                c.Add(box.Seal());
            }
            termFields.Add(c);
            var index=new Tile(50,(y-3)/5*5,30,30,bg);
            index.Text(55,y,3,color,"F");termFields.Add(new Choice{index.Seal()});
            Numeric(termFields,82,y,3,color,bg,2,"0123456789");
            if(color!=grey){
                var tag=new Tile(135,(y-3)/5*5,85,30,bg);
                tag.Text(138,y,3,color,color==gold?"NEXT":color==mint?"B":"A");termFields.Add(new Choice{tag.Seal()});
            }
        }
        Numeric(termFields,167,78,3,gold,Deep,2,"0123456789");
        Numeric(termFields,362,78,3,White,Deep,2,"0123456789");
        Numeric(termFields,178,453,3,White,Deep,2,"0123456789");
        Label(30,70,130,35,Deep,36,78,3,grey,"TARGET");
        Label(255,70,95,35,Deep,267,78,3,grey,"STEP");
        Label(475,70,310,35,Deep,482,78,3,mint,"PASS  NO OVERFLOW","A + B = NEXT");
        Label(30,445,135,35,Deep,40,453,3,grey,"DIGITS");
        Label(600,445,145,35,Deep,615,453,2,grey,"INDICES");
        Numeric(sortFields,71,78,3,White,Deep,2,"0123456789");
        Numeric(sortFields,220,78,3,White,Deep,3,"0123456789");
        Numeric(sortFields,410,78,3,gold,Deep,3,"0123456789");
        Numeric(sortFields,550,78,3,White,Deep,4,"-0123456789");
        Numeric(sortFields,676,78,3,White,Deep,4,"-0123456789");
        Label(630,70,35,35,Deep,638,78,3,grey,"/");
        Label(30,70,35,35,Deep,38,78,3,grey,"N");
        Label(180,370,50,25,Deep,184,375,2,grey,"MIN");
        Label(590,370,55,25,Deep,594,375,2,grey,"MAX");
        Label(145,70,65,35,Deep,150,78,3,grey,"CMP");
        Label(310,70,90,35,Deep,322,78,3,grey,"SWAP");
        Label(35,370,95,25,Deep,39,375,2,mint,"INPUT");
        Label(405,370,175,25,Deep,410,375,2,gold,"SORTED / PASS","WORKING");
        Label(80,165,475,40,panel,87,173,3,grey,"RV32I  /  OUTPUT STREAM");
        for(int i=0;i<5;i++)foreach(int c in new[]{gold,0x9cf,mint,grey})
            Numeric(termFields,239,134+62*i,4,c,c==gold?0x432:panel,21,"0123456789");
    }
    static Readability(){
        LabLabels();
        // Source geometry: app/desk/station.h. The focus comes from the pixels;
        // LED and the page can change a frame before the new card is presented.
        var head=new Tile(0,0,800,50,Deep);
        head.Box(0,49,800,1,0x569);head.Box(24,15,6,19,Gold);head.Box(34,10,6,24,Jade);head.Box(44,20,6,14,0x8be);
        head.Text(68,14,3,White,"S4");head.Text(126,18,2,0x9bd,"/  MARSH STATION");
        head.Text(542,18,2,Jade,"RV32I");head.Text(636,18,2,White,"800 X 600");
        for(int i=0;i<3;i++)head.Box(761+i*6,26-i*4,4,6+i*4,Jade);
        header.Add(head.Seal());
        string[] labels={"REED RUN","S2 SHELL","C PROGRAMS","SYSTEM / CPU"};
        string[] details={"WETLAND ARCADE","FILE CONSOLE","VISUAL LAB","DIAGNOSTICS"};
        int[] tones={Gold,Jade,0x9cf,Coral};
        for(int i=0;i<4;i++)for(int state=0;state<3;state++){
            bool on=state!=0;
            for(int dy=0;dy<(on?4:1);dy++){
                int x=51+370*(i&1),y=102+215*(i>>1);
                var t=new Tile(x+4,y+18,310,140,state==2?0xfe9:on?0xfec:Navy);
                t.Box(x+18,y+28,87,88,on?White:0x235);t.Icon(x+24,y+34-dy,i);
                t.Text(x+119,y+43,i==3?2:3,on?Deep:White,labels[i]);
                t.Text(x+119,y+80,2,on?0x743:0xadc,details[i]);
                t.Box(x+20,y+131,23,21,on?Deep:tones[i]);t.Text(x+27,y+135,2,on?Gold:Deep,(i+1).ToString());
                if(on){
                    t.Text(x+66,y+135,2,Deep,state==2?"OPENING":"OPEN");t.Text(x+281,y+130,3,0xa53,">");
                }else t.Box(x+281,y+140,15,3,tones[i]);
                cards[i].Add(t.Seal());
            }
        }
        foreach(string dev in new[]{"DETECTING","PS2 KBD","PS2 MOUSE","NO PS2","TEST KBD","TEST MOUSE"})
        foreach(bool intro in new[]{false,true}){
            var b=new Tile(0,535,800,65,Deep);
            b.Box(0,535,800,1,0x579);b.Box(29,553,144,30,0x235);
            b.Text(Center(101,2,dev),561,2,Jade,dev);
            string help=intro?"STARTING   /   ANY KEY TO SKIP":dev.EndsWith("MOUSE")?"LEFT OPEN     RIGHT CANCEL":
                        dev=="NO PS2"?"USB TEST   /   PRESS A KEY":"WASD   /   ENTER OPEN   /   1-4 QUICK START";
            b.Text(206,561,2,White,help);footer.Add(b.Seal());
        }
        // Fixed text and numeric fields are matched separately.
        Words(ready,230,195,340,60,Deep,Gold,400,200,7,"REED RUN");
        Words(ready,140,280,520,35,Deep,White,400,285,3,"3 WAVES    28 KILLS    3 HP","INPUT RESET   /   RETRY");
        Words(ready,160,345,480,45,Jade,Deep,400,357,3,"LEFT START    RIGHT DESK","ENTER START    ESC DESK");
        Words(ready,135,465,530,20,Deep,White,400,468,2,"U START/FIRE    D PAUSE    R RELOAD");
        string[] acc={"SW2 ACC OFF","SW2 ACC CAL","SW2 ACC ON","SW2 ACC ERR"};
        int[] tone={Foam,Gold,Jade,Coral};
        var setup=new Choice();var live=new Choice();
        for(int i=0;i<4;i++){
            var tile=new Tile(325,435,150,25,Deep);
            tile.Text(Center(400,2,acc[i]),440,2,tone[i],acc[i]);setup.Add(tile.Seal());
            var badge=new Tile(640,100,140,20,Deep);
            badge.Text(645,101,2,tone[i],acc[i]);live.Add(badge.Seal());
        }
        ready.Add(setup);playing.Add(live);
        Words(playing,0,560,800,40,Deep,Foam,400,572,2,"ARROWS AIM    SPACE FIRE    R LOAD    P PAUSE    ESC BACK",
            "LEFT FIRE     RIGHT LOAD     MIDDLE PAUSE","MIDDLE RESUME     RIGHT READY");
        Words(playing,285,175,230,35,Deep,Gold,400,181,3,"PAUSED","NEXT WAVE");
        Fixed(160,60,150,25,164,64,2,Gold,"RELOADING","EMPTY","ARMOR HIT","MISS -2","DOWN","ESCAPED","LIVE");
        Fixed(335,60,40,25,338,64,2,Foam,"HIT");Fixed(450,60,45,25,452,64,2,Foam,"ESC");
        Fixed(360,25,40,30,363,29,3,Coral,"HP");Fixed(450,25,60,30,454,29,3,Gold,"PTS");
        Fixed(640,25,25,30,642,29,3,White,"X");Fixed(225,25,25,30,228,29,3,Jade,"K");
        Fixed(290,25,60,30,290,29,3,Jade,"/28");Fixed(695,55,65,30,699,60,3,White,"/30");
        Fixed(585,60,25,25,590,64,2,White,"S");
        Fixed(160,25,20,30,164,29,3,White,"W");
        Digits(180,25,25,30,183,29,3,White,1,1,3);
        Digits(250,25,40,30,252,29,3,Jade,2,0,30);
        Digits(400,25,30,30,404,29,3,Coral,1,0,3);
        Digits(665,25,50,30,670,29,3,White,2,0,30);
        Digits(655,55,40,30,657,60,3,Gold,2,0,30);
        Digits(380,60,45,25,384,64,2,Foam,3,0,40);
        Digits(500,60,20,25,503,64,2,Foam,1,0,3);
        Digits(560,60,25,25,562,64,2,White,2,1,99);
        Digits(515,25,95,30,516,29,3,Gold,4,0,590);
        
        Words(ending,185,50,430,65,Deep,Gold,400,63,6,"VICTORY!");
        Words(ending,185,50,430,65,Deep,Coral,400,63,6,"GAME OVER");
        Words(ending,0,545,800,45,Deep,White,400,555,3,"LEFT READY   /   RIGHT DESK","ENTER OR ESC   /   READY");
        string[] stats={"SHOTS","ACCURACY","SCORE","TIME","BEST"};
        for(int i=0;i<5;i++)Words(ending,20+155*i,455,130,25,Navy,Foam,86+156*i,459,2,stats[i]);
    }
    static void Words(List<Choice> group,int x,int y,int w,int h,int bg,int fg,int mid,int top,int z,params string[] words){
        var c=new Choice();
        foreach(string s in words){
            var t=new Tile(x,y,w,h,bg);t.Text(Center(mid,z,s),top,z,fg,s);c.Add(t.Seal());
        }
        group.Add(c);
    }
    static void Fixed(int x,int y,int w,int h,int left,int top,int z,int fg,params string[] words){
        var c=new Choice();
        foreach(string s in words){
            var t=new Tile(x,y,w,h,Navy);t.Text(left,top,z,fg,s);c.Add(t.Seal());
        }
        playing.Add(c);
    }
    // Different digits can have the same RGB332 footprint. A tied match is
    // left untouched. Never substitute a guessed number for an observed sample.
    static void Digits(int x,int y,int w,int h,int left,int top,int z,int fg,int places,int low,int high){
        var c=new Choice();
        string fmt="D"+places;
        for(int i=low;i<=high;i++){
            var t=new Tile(x,y,w,h,Navy);t.Text(left,top,z,fg,i.ToString(fmt,System.Globalization.CultureInfo.InvariantCulture));c.Add(t.Seal());
        }
        playing.Add(c);
    }
    static void Observed(int[] rgb,byte[] src,int x,int y,int w,int h,int left,int top,int z,int fg,int value,int places){
        var t=new Tile(x,y,w,h,Navy);
        t.Text(left,top,z,fg,value.ToString("D"+places,System.Globalization.CultureInfo.InvariantCulture));
        if(t.Seal().Difference(src,0)==0)t.Apply(rgb,src,0);
    }
    internal static int Paint(Frame frame,int[] rgb){
        if(!frame.DDR || frame.Dim!=16 || (frame.PC>>8)==0xfe8200 || frame.Page>=2 || (frame.Status&0xe8)!=40)return 0;
        byte[] data=frame.Data;
        int changed=0;
        if(frame.Page==0 && (frame.Led>>8)==6){
            foreach(var c in lab)if(c.Paint(rgb,data,0))changed++;
            int id=(frame.Led>>4)&15;
            var fields=id==7||id==8?editFields:id==1?sortFields:id==2?termFields:id>=4&&id<=6?knobFields:null;
            if(fields!=null)foreach(var c in fields)if(c.Paint(rgb,data,0))changed++;
            return changed;
        }
        if(frame.Page==0){
            int allow=35; // the mouse is drawn above the fixed fields
            if(!header.Paint(rgb,data,allow))return 0;
            changed++;
            foreach(var c in cards)if(c.Paint(rgb,data,allow))changed++;
            if(footer.Paint(rgb,data,allow))changed++;
        }else{
            int state=frame.Led>>8;
            var group=state==16?ready:state==20 || state==21?ending:playing;
            foreach(var c in group)if(c.Paint(rgb,data,0))changed++;
            if(group==playing && changed>=4){
                Observed(rgb,data,250,25,40,30,252,29,3,Jade,frame.Led&31,2);
                if((frame.Seq&3)==1 && (frame.Meta>>11)<=30)
                    Observed(rgb,data,655,55,40,30,657,60,3,Gold,frame.Meta>>11,2);
            }
        }
        return changed;
    }
}
}
