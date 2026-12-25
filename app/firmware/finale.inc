/* One command per poll, including during the end sequence. All y positions
 * are local to the 160x120 field. The lower panel clips the rising figure. */
static int procession(Command *c,unsigned t,unsigned k){
    static const int launch[]={0,10,16,5};
    static const int goal[]={6,37,103,134};
    static const int floor_y[]={42,52,52,42};
    unsigned i=k>>1;int q=(int)t-launch[i];
    if(q<0)return 0;
    int x=i<2?-20+q*2:160-q*2;
    if(i<2?x>goal[i]:x<goal[i])x=goal[i];
    int y=floor_y[i]-(q<20?(20-q)/2:0);
    unsigned pose=((t>>2)+i)&1;
    if(i>=2)pose+=2;
    return tile(c,x+16*(k&1),y,k&1?4:16,16,G_FLOCK+2*pose+(k&1));
}
static unsigned centered(const Scene *s,unsigned i,unsigned right){
    unsigned v=stat_word(s,i,right);
    if(i==0){
        unsigned d=right?v:stat_word(s,0,1);
        return right?(d>>16)|0x20200000u:0x2020u|(d<<16);
    }
    if(i==2){
        unsigned d=right?v:stat_word(s,2,1);
        return right?(d>>16)|0x20200000u:FOUR(' ',s->score<0?'-':'+',d,d>>8);
    }
    if(i==4)return right?FOUR('0'+s->best-(s->best<10?0:s->best<20?10:s->best<30?20:30),' ',' ',' '):
                         0x202020u|((pair(s->best)&255)<<24);
    return v;
}
static int finale(Command *c,const Scene *s,unsigned k){
    static const char labels[5][17]={
        " TOTAL   SHOTS  ","        ACCURACY","         SCORE  ","          TIME  ","  MAX    STREAK "};
    unsigned t=s->ending-ENTRANCE;
    if(k==0){*c=(Command){G_RING,PACK(0,288),0,0};return 1;}
    if(k==1)return rect(c,0,0,160,16,0);
    if(k==2 || k==3)return word(c,48+32*(k-2),2,four("VICTORY!"+4*(k-2)),G_ZOOM|COLOR(15,0));
    if(k==4)return rect(c,0,15,160,1,11);
    if(k<13)return procession(c,t,k-5);
    if(k<19){
        unsigned j=k-13;
        int y=t<6?74:t<31?74-2*((int)t-6):24;
        unsigned pose=t<26?0:t<43?1:2;
        return tile(c,68+16*(j&1),y+16*(j>>1),j&1?8:16,16,G_CAST+6*pose+j);
    }
    if(k==19)return rect(c,0,74,160,46,0);
    if(k<25)return rect(c,1+32*(k-20),75,30,1,(k&1)?11:10);
    if(k<30)return word(c,40+16*(k-25),112,four((s->mouse?" L READY   R DESK   ":" ENTER / ESC  READY ")+4*(k-25)),COLOR(0,11));
    if(t<50 || k>=64)return -1;
    if(k>=60){
        unsigned text[]={four("KILL"),number(' ',s->kills),four(" HIT"),number(' ',s->target_hits)};
        return word(c,48+16*(k-60),105,text[k-60],COLOR(7,0));
    }
    if(k<50){
        unsigned j=k-30,i=j>>2;
        return word(c,32*i+16*(j&1),79+7*((j>>1)&1),four(labels[i]+4*(j&3)),COLOR(6,0));
    }
    unsigned j=k-50,i=j>>1;
    return word(c,32*i+16*(j&1),98,centered(s,i,j&1),COLOR(i==2?15:10,0));
}
