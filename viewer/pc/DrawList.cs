using System;
namespace Nexys {
static class DrawList {
    static readonly int[] font=Frame.Read("field_font.hex");
    static int Signed(int v){return ((v&2047)^1024)-1024;}
    static bool Mark(int shape,int u,int v) {
        int x=Math.Abs(u-3),y=Math.Abs(v-3);
        switch(shape){
            case 0:return x+y<=3 || x==0 || y==0;
            case 1:return x+y<5;
            case 2:return x<=1 && y<=3;
            case 3:return y<=1 && x<=3;
            case 4:return u+v>=5 && u+v<=7;
            case 5:return Math.Abs(u-v)<=1;
            case 6:return x+y==3;
            default:return u<=v;
        }
    }
    static int Color(int v,int d) {
        return ((v>>8)*d/16)*0x110000+((v>>4&15)*d/16)*0x1100+((v&15)*d/16)*17;
    }
    static bool Backed(int[] ops,int i,int x,int y,int w,int h){
        if((ops[1]&2048)!=0)return true;
        for(int k=i-4;k>=0;k-=4){
            if((ops[k]&3)!=0)continue;
            int a=Signed(ops[k+1]),b=Signed(ops[k+1]>>16),d=ops[k+2];
            if(a<=x && b<=y && a+(d&1023)>=x+w && b+(d>>16&1023)>=y+h)return true;
        }
        return false;
    }
    public static int Paint(Frame f,int[] rgb) {
        var ops=f.Commands;
        if(ops.Length==0)return 0;
        int[] source=(int[])rgb.Clone();
        if((ops[1]&2048)!=0){
            int bg=Color(0x112,f.Dim);
            for(int j=0;j<rgb.Length;j++)rgb[j]=bg;
        }
        int letters=0;
        for(int i=0;i<ops.Length;i+=4){
            int shape=ops[i]&3,rate=ops[i]>>2&1023,xy=ops[i+1],wh=ops[i+2],detail=ops[i+3];
            int x0=Signed(xy),y0=Signed(xy>>16);
            int w=wh&1023,h=wh>>16&1023,x1=Math.Min(800,x0+w),y1=Math.Min(600,y0+h);
            int color=Color((wh>>26&63)*64+(wh>>10&63),f.Dim);
            if(shape==1){
                letters+=w*7/(6*h);
                // Arbitrary background under transparent text cannot be
                // recovered from a 1:5 sample. Report it, preserving the
                // original sample rather than inventing a solid colour.
                if(!Backed(ops,i,x0,y0,w,h))f.SampledBackdrop=true;
            }
            // Non-text imagery is sampled once, from this very same frame.
            bool image=shape==2 || (shape==3 && (detail&256)!=0);
            for(int y=Math.Max(0,y0);y<y1;y++){
                int v=(y-y0)*rate>>8&7;
                int start=Math.Max(0,x0);
                if(start>=x1)continue;
                if(image){Array.Copy(source,800*y+start,rgb,800*y+start,x1-start);continue;}
                for(int x=start;x<x1;x++){
                    int u=(x-x0)*rate>>8&63;
                    if(shape==1){
                        int k=Math.Min(3,u/6),bit=u-6*k;
                        if(bit>=5 || (font[((detail>>(8*k))&127)*8+v]&(16>>bit))==0)continue;
                    }else if(shape==3){
                        int order=((x^y)&1)*4+(y&1)*2+(((x^y)>>1)&1);
                        if(order>=(detail>>4&15) || !Mark(detail&7,u&7,v))continue;
                    }
                    rgb[y*800+x]=color;
                }
            }
        }
        return letters;
    }
}
}
