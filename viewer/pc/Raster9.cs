// Native scan converter. Inputs are the front-buffer sideband captured by the FPGA.
// Keep arithmetic in the RTL's integer domains until the last RGB444 -> RGB888 step.
using System;
using System.IO;
using System.Reflection;
using System.Threading.Tasks;
namespace Nexys {
static class Raster9 {
    const int W=800,H=600,Rows=30;
    static Stream Resource(string name) {
        var s=Assembly.GetExecutingAssembly().GetManifestResourceStream(name);
        if(s==null)throw new InvalidDataException(name);
        return s;
    }
    static int[] Hex(string name,int count) {
        using(var r=new StreamReader(Resource(name))) {
            string[] lines=r.ReadToEnd().Split((char[])null,StringSplitOptions.RemoveEmptyEntries);
            if(lines.Length!=count)throw new InvalidDataException(name);
            return Array.ConvertAll(lines,p=>Convert.ToInt32(p,16));
        }
    }
    static readonly int[] az=Hex("az.hex",W),el=Hex("el.hex",H),ridge=Hex("ridges.hex",4096),
        clouds=Hex("clouds.hex",4096),font=Hex("field_font.hex",1024),pal=Hex("r9_palette.hex",256),
        glow=Hex("glow.hex",4096);
    static readonly byte[] atlas;
    static readonly int[][] rgbMap=new int[17][];
    static readonly int[] gradient=new int[512*16],mark=new int[512],bayer=new int[16];
    static readonly ParallelOptions parallel=new ParallelOptions { MaxDegreeOfParallelism=8 };
    static int Quant(int v,int f){return (((v&255)>>4)+((v&15)>f?1:0))&15;}
    static Raster9(){
        using(var input=new BinaryReader(Resource("atlas.bin")))atlas=input.ReadBytes(47*8192);
        if(atlas.Length!=47*8192)throw new InvalidDataException("atlas.bin");
        for(int dim=0;dim<=16;dim++) {
            int[] lut=rgbMap[dim]=new int[4096];
            for(int v=0;v<4096;v++)lut[v]=((v>>8)*dim>>4)*0x110000+((v>>4&15)*dim>>4)*0x1100+((v&15)*dim>>4)*17;
        }
        var ramp=Hex("ramp.hex",512);
        for(int n=0;n<512;n++)for(int f=0;f<16;f++){
            int p=ramp[n];
            gradient[n*16+f]=(Quant(p>>16,f)<<8)|(Quant(p>>8,f)<<4)|Quant(p,f);
        }
        for(int y=0;y<4;y++)for(int x=0;x<4;x++)
            bayer[y*4+x]=(((x^y)&1)<<3)|((y&1)<<2)|((x^y)&2)|(y>>1);
        for(int k=0;k<8;k++)for(int v=0;v<8;v++)for(int u=0;u<8;u++){
            int x=Math.Abs(u-3),y=Math.Abs(v-3);
            bool ink;
            switch(k){
                case 0:ink=x+y<=3 || x==0 || y==0;break;
                case 1:ink=x+y<5;break;
                case 2:ink=x<=1 && y<=3;break;
                case 3:ink=y<=1 && x<=3;break;
                case 4:ink=u+v>=5 && u+v<=7;break;
                case 5:ink=Math.Abs(u-v)<=1;break;
                case 6:ink=x+y==3;break;
                default:ink=u<=v;break;
            }
            mark[k*64+v*8+u]=ink?1:0;
        }
    }

    // One predecoded column for each of the 800 azimuth samples.
    struct Column {
        public int U,SunX2,Reflection,Summit,Ridge,Forest,Shore,Seed,Blade,Top,Bottom;
    }
    sealed class Background {
        public readonly int[] Pixels=new int[W*H];
        public readonly Column[] Cols=new Column[W];
        public int Camera,Env;
        public bool Valid;
        public void Prepare(int camera,int env){
            for(int x=0;x<W;x++){
                int c=(camera+az[x])&4095,t=ridge[c],cl=clouds[(c+(env>>2&4095))&4095];
                int delta=((c-203+2048)&4095)-2048;
                Cols[x]=new Column {
                    U=c,SunX2=delta*delta,Reflection=Math.Abs(delta),
                    Summit=1195-((t>>24)&255),Ridge=1195-((t>>16)&255),Forest=1191-((t>>8)&255),
                    Shore=1370-(t&255),Seed=(((c>>5^c>>8)&7)<<3)|(c>>9^6),
                    Blade=1362-(t&255)-((c>>4&7)<<2),Top=1136-(cl>>9),Bottom=1136-(cl&511)
                };
            }
            Camera=camera;Env=env;
        }
        public void Lines(int start,int end){
            int env=Env,camera=Camera,time=env&65535;
            bool night=(env&0x10000)!=0,evening=(env&0x20000)!=0,sky=(env&0x1000000)==0,
                land=(env&0x2000000)==0,lake=(env&0x4000000)==0,grass=(env&0x8000000)==0;
            int jitter=((time&32)!=0?~time:time)>>2&7;
            for(int y=start;y<end;y++){
                int d=((camera>>16)+el[y])&4095,dy=((d-1050+2048)&4095)-2048,y2=dy*dy;
                int rip=((d&31)<<4)+((d>>5&7)<<6)+(time>>1);
                int wind=jitter+(d>>4&127),stars=(d>>6)*47,drift=(d>>6)*13+(d>1140?(time>>3&15):0);
                for(int x=0;x<W;x++){
                    int j=y*W+x,f=bayer[(y&3)*4+(x&3)]>>1;
                    if(env<0){
                        Pixels[j]=x<200?(((x^y)&1)!=0?0xfff:0):x<400?((x&15)==3 || (y&15)==4?0x0f9:0x124)
                          :x<600?((x&240)<<4)|(y&240)|(f<<1)|1:(x*13+y*337+(x^y))&4095;
                        continue;
                    }
                    int c=Cols[x].U,seed=Cols[x].Seed,shore=Cols[x].Shore;
                    bool sunset=evening && f<(env>>20&15);
                    int reedColor=night?0x253:sunset?0x963:0x684,beach=night?0x132:sunset?0x432:0x353;
                    int glint=(c-(c>>6)*21-stars)&63,fall=(d-drift-(c>>6)*27)&63;
                    int sparkle=(c>>4)+(d>>5)+(time>>2);
                    int a;
                    if(lake && d>=1200){
                        int flow=c+rip;
                        a=night?(d<1252?0x347:d<1320?0x235:0x124):
                            sunset?(d<1240?0x967:d<1330?0x657:0x436):
                            d<1248?0x6bc:d<1300?0x4ab:d<1380?0x389:0x267;
                        if((((flow+((d&15)<<3))&120)==0 && (d&14)==0) || ((flow&224)==32 && (d&31)==10))
                            a=night?0x569:sunset?0xda9:0x9dd;
                        if(Cols[x].Reflection<24+(flow&63) && ((d&15)==0 || ((d&6)==2 && (flow&64)!=0)))
                            a=night?0xfea:sunset?0xfd9:0xcef;
                        if(d>=shore-4)a=reedColor;
                        if(d>=shore)a=beach;
                    }else{
                        int dist=(d+4*f)&4095;
                        a=night?(dist<912?0x112:dist<978?0x224:dist<1024?0x237:dist<1072?0x448:dist<1112?0x759:dist<1152?0xb78:0xfa8):
                          sunset?(dist<952?0x346:dist<1020?0x658:dist<1080?0x968:dist<1120?0xd88:dist<1164?0xfb8:0xfd9):
                          dist<572?0x258:dist<740?0x369:dist<882?0x47a:dist<946?0x58b:dist<1010?0x69c:
                          dist<1060?0x7ad:dist<1110?0x8ce:dist<1160?0xade:0xced;
                        if(sky){
                            int r=Cols[x].SunX2+y2,top=Cols[x].Top,bottom=Cols[x].Bottom;
                            if(r<3025)a=night?0xfea:0xffc;
                            if(r<2116)a=night?0xffe:0xfff;
                            if(!night && d>=top-521 && d<bottom-521)a=sunset?0x978:0x7ac;
                            if(d>=top && d<bottom)a=d+3>=bottom?(night?0x976:0xfff):(night?0xb8a:sunset?0xfbb:0xdef);
                            if(night && d<1090 && glint==0 && fall==0)a=(sparkle&64)!=0?0xffd:0x8ab;
                        }
                        if(land){
                            if(d>=Cols[x].Summit)a=night?0x548:sunset?0xa67:0x69a;
                            if(d>=Cols[x].Ridge)a=night?0x335:sunset?0x755:0x477;
                            if(d>=Cols[x].Forest)a=night?0x123:sunset?0x433:0x254;
                            if(d>=1185)a=night?0x234:sunset?0x854:0x574;
                            if(d>=1195)a=night?0x112:0x133;
                        }
                    }
                    if(grass){
                        if(d>1384+seed){
                            int key=((c>>5)^(d>>4)^((d>>3&7)<<2)^(c>>10))&31;
                            int sx=(c-((d>>5&7)<<2)-key)&31,sy=(d-((c>>5)^(d>>7)))&31;
                            int lx=(sx+(sy>>2))&31,rx=(sx-((sy>>1)&7))&31;
                            a=(key&4)!=0?beach:(night?0x132:sunset?0x542:0x363);
                            if(sy<12 && (lx==8 || lx==9 || rx==1))a=reedColor;
                            if((key&7)==5 && sy<4 && sx<3)a=sunset?0xc95:0xac6;
                        }else{
                            int pole=shore-seed,reed=(c+wind)&31,blade=Cols[x].Blade;
                            if(d>=pole && reed<2)a=beach;
                            if(d>=pole && d<pole+13 && (reed<4 || reed>29))a=reed<4?0x742:0xc83;
                            if(d>=blade && reed>=16 && reed<19)a=reedColor;
                            if(d>=blade+9 && ((c-(d>>2&15))&31)<3)a=beach;
                        }
                        if((night || sunset) && d>1130 && d<1410 && glint<2 && fall<2 && (sparkle&128)!=0)a=0xfd6;
                    }
                    Pixels[j]=a;
                }
            }
        }
    }
    [ThreadStatic] static Background cached;

    // Four adjacent field texels, exact 4-bit fractions and two rounded blends.
    static void Surface(int[] pixels,byte[] map,bool wet,int y,int left,int right,int tx,int ty,int rate){
        int v=Math.Min(47,ty>>8&127),wy=ty>>4&15,top=v*96,bottom=v==47?top:top+96;
        int yoff=y*W,order=(y&3)*4;
        for(int x=left;x<right;x++,tx+=rate){
            int u=Math.Min(95,tx>>8&127),n=u==95?95:u+1,wx=tx>>4&15;
            int a=(map[top+u]*(16-wx)+map[top+n]*wx+8)>>4;
            int b=(map[bottom+u]*(16-wx)+map[bottom+n]*wx+8)>>4;
            int level=(a*(16-wy)+b*wy+8)>>4;
            pixels[yoff+x]=gradient[(wet?4096:0)+level*16+bayer[order+(x&3)]];
        }
    }
    static void Sprite(int[] pixels,int y,int left,int right,int tx,int ty,int rate,int arg,int env) {
        int v=ty>>8&127,baseIndex=(arg&63)*8192+v*64,flip=(arg&64)!=0?63:0,tint=arg>>7&7;
        for(int x=left;x<right;x++,tx+=rate){
            int u=tx>>8&63,id=atlas[baseIndex+(u^flip)];
            if(id==255)continue;
            int value=pal[id];
            switch(tint){
                case 1:if(id==11)value=0xbe4;break;
                case 2:if(id==7)value=(v&4)!=0?0xabd:0x789;
                    else if(id==6 || id==159)value=0x345;else if(id==11)value=0xe94;break;
                case 3:if(id==7)value=0x4ff;else if(id==6)value=0x36a;else if(id==11)value=0xf65;break;
                case 4:if(id==7)value=((u+v+env)&31)<4?0xfff:0xff5;
                    else if(id==6 || id==159)value=0xfa2;else if(id==11)value=0xfd6;break;
                case 5:if(id!=0)value=0xfff;break;
                case 6:value=0x124;break;
            }
            pixels[y*W+x]=value;
        }
    }
    static int Signed(int v){return ((v&2047)^1024)-1024;}
    static void Overlay(int[] pixels,int[] ops,int env,byte[] grid,bool wet,int start,int end){
        for(int i=0;i<ops.Length;i+=4){
            int xy=ops[i+1],wh=ops[i+2],y0=Signed(xy>>16),y1=Math.Min(end,y0+(wh>>16&1023));
            int first=Math.Max(start,y0);
            if(first>=y1)continue;
            int x0=Signed(xy),x1=Math.Min(W,x0+(wh&1023)),left=Math.Max(0,x0);
            if(left>=x1)continue;
            int kind=ops[i]&3,rate=ops[i]>>2&1023,arg=ops[i+3],ink=(wh>>26&63)*64+(wh>>10&63);
            for(int y=first;y<y1;y++){
                int tx=(left-x0)*rate,ty=(y-y0)*rate,row=y*W;
                switch(kind){
                    case 0:
                        for(int k=row+left,last=row+x1;k<last;k++)pixels[k]=ink;
                        break;
                    case 1:
                        int v=ty>>8&7;
                        for(int x=left;x<x1;x++,tx+=rate){
                            int u=tx>>8&63,digit=u>=18?3:u>=12?2:u>=6?1:0,col=(u-digit*6)&7;
                            if(col<5 && (font[(arg>>(digit*8)&127)*8+v]&(16>>col))!=0)pixels[row+x]=ink;
                        }
                        break;
                    case 2:
                        if((arg&63)==47)Surface(pixels,grid,wet,y,left,x1,tx,ty,rate);
                        else Sprite(pixels,y,left,x1,tx,ty,rate,arg,env);
                        break;
                    case 3:
                        if((arg&256)!=0){
                            int baseGlow=((arg&240)<<4)+(Math.Abs((ty>>8&15)*2-10-(arg>>1&1))&15);
                            for(int x=left;x<x1;x++,tx+=rate){
                                int value=glow[baseGlow+((Math.Abs((tx>>8&15)*2-10-(arg&1))&15)<<4)];
                                if(value!=0)pixels[row+x]=value;
                            }
                        }else{
                            int baseMark=(arg&7)*64+(ty>>8&7)*8,opacity=(arg>>4&15)*2;
                            for(int x=left;x<x1;x++,tx+=rate)
                                if(bayer[(y&3)*4+(x&3)]<opacity && mark[baseMark+(tx>>8&7)]!=0)pixels[row+x]=ink;
                        }
                        break;
                }
            }
        }
    }
    public static int Paint(int[] rgb,int[] ops,int camera,int env,int dim,byte[] grid,bool wet){
        if(rgb==null || rgb.Length!=W*H || (uint)dim>16 || ops==null ||
            (ops.Length&3)!=0 || ops.Length>1024)throw new ArgumentException("Invalid native frame");
        int letters=0;
        for(int i=0;i<ops.Length;i+=4){
            int wh=ops[i+2],kind=ops[i]&3,h=wh>>16&1023,w=wh&1023;
            if(w==0 || h==0)throw new InvalidDataException("Empty rectangle");
            if(kind==1)letters+=w*7/(6*h);
            if(kind==2){
                int id=ops[i+3]&63;
                if(id>47 || (id==47 && (grid==null || grid.Length!=96*48)))
                    throw new InvalidDataException("Missing image or field surface");
            }
        }
        int[] lut=rgbMap[dim];
        bool solid=(env&0x40000000)!=0;
        var bg=cached;
        if(!solid && bg==null)cached=bg=new Background();
        bool update=!solid && (!bg.Valid || bg.Camera!=camera || bg.Env!=env);
        if(update){bg.Valid=false;bg.Prepare(camera,env);}
        // Fixed row ranges keep every write disjoint while preserving command order.
        Parallel.For(0,H/Rows,parallel,band=>{
            int start=band*Rows,end=start+Rows,at=start*W,last=end*W;
            if(solid){
                int color=env>>16&4095;
                for(int p=at;p<last;p++)rgb[p]=color;
            }else{
                if(update)bg.Lines(start,end);
                Array.Copy(bg.Pixels,at,rgb,at,Rows*W);
            }
            Overlay(rgb,ops,env,grid,wet,start,end);
            for(int p=at;p<last;p++)rgb[p]=lut[rgb[p]];
        });
        if(update)bg.Valid=true;
        return letters;
    }

    // Centre pixel of each 5x5 block, matching the original RGB332 monitor tap.
    public static byte[] Sample(int[] rgb){
        var data=new byte[160*120];
        for(int y=0;y<120;y++)for(int x=0;x<160;x++){
            int v=rgb[(y*5+2)*W+x*5+2];
            data[y*160+x]=(byte)(((v>>16)&224)|((v>>11)&28)|((v>>6)&3));
        }
        return data;
    }
}
}
