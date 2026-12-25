using System;
namespace Nexys {
// Five 3x glyph fields do not survive 5:1 decimation. Read the actual pixels
// from both byte planes of scanlines 480..527. Never infer a score from a tie.
sealed class ScoreStrip {
    static readonly int[] bands={21,22,46,47};
    readonly byte[] planes=new byte[4*19200];
    readonly Action<int> request;
    int led=-1,index=-1,tries,ready;
    int[] pixels;
    DateTime deadline;
    public bool Failed {get{return tries>=3 && index<0;}}
    public bool Complete {get{return ready==5;}}
    public ScoreStrip(Action<int> send){request=send;}
    public void Clear(){
        if(index>=0)request(0);
        index=led=-1;tries=ready=0;pixels=null;
    }
    void Next(DateTime now){
        deadline=now.AddMilliseconds(850);
        request(index<4?bands[index]:0);
    }
    public void Tick(DateTime now){
        if(index<0 || now<deadline)return;
        if(++tries<3)Next(now);
        else {request(0);index=-1;}
    }
    static bool Ending(Frame f){
        return f!=null && f.Page==1 && f.DDR && f.Dim==16 && ((f.Led>>8)==20 || (f.Led>>8)==21);
    }
    // Require the displaced bottom edge to be gone on each animated card.
    static int Count(Frame f){
        int n=0;
        for(int i=0;i<5;i++){
            int u=(22+i*156)/5;
            if(f.Data[90*160+u]!=4 || f.Data[103*160+u]!=4 || f.Data[104*160+u]!=0)break;
            n++;
        }
        return n;
    }
    static bool Matches(int[] rgb,Frame f,int count){
        if(rgb==null)return false;
        for(int y=2;y<40;y+=5)for(int x=2;x<156*count;x+=5){
            int c=rgb[y*800+x];
            int q=((c>>21)<<5)|(((c>>13)&7)<<2)|((c>>6)&3);
            if(q!=f.Data[(96+y/5)*160+x/5])return false;
        }
        return true;
    }
    public void Receive(Frame f,DateTime now){
        if(!Ending(f)){Clear();return;}
        if(led!=f.Led){Clear();led=f.Led;}
        if((f.PC>>8)==0xfe8200){
            if(index>=0 && index<4 && f.PC==0xfe820000u+bands[index]){
                Buffer.BlockCopy(f.Data,0,planes,index*19200,19200);
                ++index;Next(now);
            }
            return;
        }
        int count=Count(f);
        if(count<ready || (ready>0 && !Matches(pixels,f,ready))){Clear();led=f.Led;}
        if(index==4){
            index=-1;
            int[] strip=new int[40*800];
            for(int i=0;i<strip.Length;i++){
                int upper=planes[i+38400],lower=planes[i];
                if(upper>15){++tries;return;}
                strip[i]=((upper<<16)|((lower>>4)<<8)|(lower&15))*17;
            }
            // A new card can settle while reading. Accept only the verified prefix.
            int matched=count;
            while(matched>ready && !Matches(strip,f,matched))matched--;
            if(matched>ready){pixels=strip;ready=matched;tries=0;}
            else ++tries;
        }
        if(index<0 && count>ready && tries<3){index=0;Next(now);}
    }
    public void Apply(Frame f,int[] rgb){
        if(!Ending(f) || led!=f.Led || (f.PC>>8)==0xfe8200)return;
        int count=ready;
        if(count>0 && Matches(pixels,f,count)){
            for(int y=0;y<40;y++)Array.Copy(pixels,y*800,rgb,(480+y)*800,count==5?800:count*156);
        }
        // A short loading ellipsis is preferable to a sampled, ambiguous number.
        for(int i=count;i<5;i++){
            int x=14+156*i,u=(x+8)/5,bottom=111;
            while(bottom>=103 && f.Data[bottom*160+u]!=4)bottom--;
            if(bottom<103 || f.Data[(bottom-11)*160+u]!=4)continue;
            int center=(bottom-4)*5+2;
            for(int y=center-15;y<center+15;y++)
                for(int j=x+5;j<x+140;j++)rgb[y*800+j]=0x112233;
            for(int y=center-2;y<=center+2;y++)
                for(int j=-1;j<=1;j++)for(int k=-2;k<=2;k++)rgb[y*800+x+72+j*10+k]=0x9ab5c7;
        }
    }
}
}
