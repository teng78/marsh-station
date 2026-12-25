#pragma once
// Keyboard and mouse share the same commands, including the on-screen keys.
enum {LINES9=8,COLS9=48};
static void keyboard9(Ui9 *u){
    static const char *const letters[]={"1234567890.,","qwertyuiop/-","asdfghjkl:'?","zxcvbnm_!+*="};
    for(int i=0;i<4;i++){
        int y=335+i*33;
        char s[49];
        for(int j=0;j<12;j++){
            int k=letters[i][j];
            if(k>='a' && k<='z' && u->shift)k-=32;
            s[j*4]=(char)k;
            s[j*4+1]=s[j*4+2]=s[j*4+3]=' ';
            hit(u,68+j*48,y,48,32,k);
        }
        s[45]=0;
        box(68,y,576,31,i&1?0x234:0x235);
        text(86,y+9,2,PEARL,s);
    }
    button9(u,648,335,84,31,SHIFT,"SHIFT",u->shift);
    button9(u,648,368,84,31,8,"DEL",0);
    button9(u,648,401,84,31,' ',"SPACE",0);
    button9(u,648,434,84,31,ENTER,u->modal?"OK":"ENTER",1);
}
static void refresh9(Ui9 *u){
    vfs_pwd(u->path,sizeof u->path);
    int i=0;
    while(i<CHILDREN && vfs_readdir(".",i,&u->rows[i])>0)i++;
    u->nfiles=i;
    u->selected=clamp9(u->selected,0,i?i-1:0);
}
static void files9(Ui9 *u){
    unsigned n=len(u->path);
    text(68,103,2,accent(),"DDR2");
    text(142,103,2,PEARL,u->path+(n>48?n-48:0));
    box(68,132,448,316,DEEP);
    int first=u->selected>7?u->selected-7:0;
    for(int i=0;i<8 && first+i<u->nfiles;i++){
        Info *r=&u->rows[first+i];
        int y=138+i*38,on=first+i==u->selected;
        if(on)box(73,y,438,36,accent());
        hit(u,73,y,438,36,ROW+first+i);
        text(85,y+11,2,on?DEEP:r->type==DIRECTORY?HONEY:0x9bf,r->type==DIRECTORY?"DIR":packaged(r->id)?"C":"TXT");
        text(139,y+11,2,on?DEEP:PEARL,r->name);
        if(r->type==REGULAR)num9(444,y+11,2,on?DEEP:0xacf,r->size);
    }
    if(!u->nfiles)text(95,156,2,0xacf,"THIS FOLDER IS EMPTY");
    button9(u,530,132,96,40,K_UP,"UP",0);
    button9(u,634,132,96,40,K_DOWN,"DOWN",0);
    button9(u,530,178,200,40,8,"DEL  /  PARENT",0);
    if(u->nfiles && packaged(u->rows[0].id)){
        text(545,252,2,0xacf,"C PROGRAMS");
        text(545,282,2,0xacf,"READ ONLY");
        button9(u,530,350,200,46,'v',"V  /  SOURCE",0);
        button9(u,530,408,200,40,ENTER,"ENTER  /  RUN",1);
        footer9("RUN THE COMPILED LAB  /  ESC RETURNS TO FILES");
        return;
    }
    button9(u,530,224,200,40,'m',"M  /  FOLDER",0);
    button9(u,530,270,200,40,'n',"N  /  NEW FILE",0);
    button9(u,530,316,200,40,'c',"C  /  COPY",0);
    button9(u,530,362,200,40,'d',"D  /  DELETE",0);
    button9(u,530,408,200,40,ENTER,"ENTER  /  OPEN",1);
    footer9("DDR2 ONLY   /   RESET CLEARS ALL DESKTOP FILES");
}
static void file_action(Ui9 *u,int k){
    int i=u->selected,e=0;
    Info *r=&u->rows[i];
    if(k>=ROW && k<ROW+u->nfiles){
        u->selected=k-ROW;
        if(i!=u->selected)return;
        k=ENTER;
    }
    if(k==K_DOWN || k==K_UP)u->selected=clamp9(i+(k==K_DOWN?1:-1),0,u->nfiles?u->nfiles-1:0);
    else if(k==8 || k==K_LEFT || ((k==ENTER || k==K_RIGHT) && u->nfiles && r->type==DIRECTORY)){
        e=vfs_chdir(k==8 || k==K_LEFT?"..":r->name);
        if(!e){u->selected=0;refresh9(u);}
    }else if(u->nfiles && packaged(r->id)){
        if(k==ENTER || k==K_RIGHT)launch_program(r->id-PROGRAM_FIRST);
        else if(k=='v' || k=='V'){
            u->note_len=get9(r->id,0,scratch,FILE_MAX_S1);
            assign(u->name,r->name);
            u->reader=1;u->first=u->caret=0;
        }else u->message="READ ONLY";
    }else if((k==ENTER || k==K_RIGHT) && u->nfiles){
        u->note_len=get9(r->id,0,scratch,FILE_MAX_S1);
        assign(u->name,r->name);
        u->keep_file=1;
        go(u,EDIT_NOTE);
    }else{
        u->input[0]=0;
        if(k=='n' || k=='N')u->modal=NEWFILE;
        if(k=='m' || k=='M')u->modal=MKDIR;
        if(u->nfiles && (k=='c' || k=='C')){
            if(r->type==REGULAR)u->modal=DUPLICATE;
            else e=IS_DIR;
        }
        if(u->nfiles && (k=='d' || k=='D')){
            if(r->id==PROGRAMS_DIR)e=READ_ONLY;
            else u->modal=DELETE_FILE;
        }
    }
    if(e)u->message=vfs_reason(e);
}
static void prompt9(Ui9 *u){
    if(u->modal==CONFIRM || u->modal==DELETE_FILE){
        int del=u->modal==DELETE_FILE;
        center_text(400,176,3,PEARL,del?"DELETE THIS ITEM?":"UNSAVED CHANGES");
        center_text(400,217,2,HONEY,del?u->rows[u->selected].name:"SAVE TO DDR2 BEFORE LEAVING?");
        button9(u,143,289,158,54,ENTER,del?"ENTER YES":"ENTER SAVE",1);
        if(!del)button9(u,321,289,158,54,'d',"D DISCARD",0);
        button9(u,499,289,158,54,ESC,"ESC CANCEL",0);
        return;
    }
    static const char *const names[]={"","NEW FILE","NEW FOLDER","COPY AS","","SAVE AS"};
    text(72,136,3,accent(),names[u->modal]);
    box(70,184,660,55,DEEP);
    text(90,202,3,PEARL,u->input);
    box(90+18*len(u->input),199,2,26,HONEY);
    text(74,267,2,0xacf,"1-23 CHARS  /  ENTER ACCEPT  /  ESC CANCEL");
    keyboard9(u);
}
static void save9(Ui9 *u){
    if(!*u->name){u->input[0]=0;u->modal=NAME_NOTE;return;}
    int e=vfs_store(u->name,scratch,u->note_len,0);
    if(e){u->message=vfs_reason(e);return;}
    u->modal=0;u->dirty=0;u->message="SAVED";
    if(u->pending)go(u,u->pending);
}
static void answer9(Ui9 *u,int k){
    if(k==ESC){u->modal=0;u->pending=0;return;}
    if(u->modal==CONFIRM){
        if(k==ENTER || k=='s')save9(u);
        if(k=='d' || k=='D'){u->dirty=0;go(u,u->pending);}
        return;
    }
    int e=0;
    if(u->modal==DELETE_FILE){
        if(k!=ENTER)return;
        e=vfs_unlink(u->rows[u->selected].name);
        u->modal=0;
    }else{
        unsigned n=len(u->input);
        if(k==SHIFT)u->shift^=1;
        if(k==8 && n)u->input[n-1]=0;
        if(k>=32 && k<=126){
            if(n<NAME_MAX_S1){u->input[n]=k;u->input[n+1]=0;}
            else u->message="NAME FULL";
        }
        if(k!=ENTER)return;
        char *name=u->input;
        Info prev;
        if(!n || name[n-1]=='/'){u->message="BAD NAME";return;}
        if(!vfs_stat(name,&prev)){u->message="EXISTS";return;}
        if(u->modal==NAME_NOTE){
            assign(u->name,name);save9(u);
            if(u->modal==NAME_NOTE)u->name[0]=0;
            return;
        }
        if(u->modal==MKDIR)e=vfs_mkdir(name);
        else{
            int m=0;
            if(u->modal==DUPLICATE)m=get9(u->rows[u->selected].id,0,scratch,FILE_MAX_S1);
            e=vfs_store(name,scratch,m,0);
        }
        if(!e){
            u->modal=0;
            refresh9(u);
            for(int i=0;i<u->nfiles;i++)if(same(name,u->rows[i].name))u->selected=i;
            if(u->nfiles && same(name,u->rows[u->selected].name) && u->rows[u->selected].type==REGULAR)
                u->message="CREATED";
            return;
        }
    }
    if(e)u->message=vfs_reason(e);
    if(!u->modal)refresh9(u);
}
// Soft wraps never insert a byte. At an exact width, a following newline
// belongs to that row, so cursor motion and mouse hits agree at column 48.
static int next_line(int p,int n){
    int stop=clamp9(p+COLS9,p,n);
    while(p<stop && scratch[p]!='\n')p++;
    if(p<n && scratch[p]=='\n')p++;
    return p;
}
static int line_start(int caret,int n,int *prev){
    int at=0;*prev=0;
    while(at<n){
        int end=next_line(at,n);
        if(caret<end || (end==n && scratch[n-1]!='\n'))break;
        *prev=at;at=end;
    }
    return at;
}
static int at_col(int start,int col,int n){
    int stop=next_line(start,n);
    if(stop>start && (scratch[stop-1]=='\n' || stop<n))stop--;
    return clamp9(start+col,start,stop);
}
static void note9(Ui9 *u){
    text(72,99,2,accent(),*u->name?u->name:"Untitled");
    num9(432,99,2,PEARL,u->note_len);
    text(492,99,2,0xacf,u->dirty?"/4096 *":"/4096");
    if(u->reader)text(607,99,2,HONEY,"READ ONLY");
    else button9(u,601,89,131,32,SAVE_NOTE,"SAVE",1);
    box(67,128,666,199,DEEP);
    int n=u->note_len,c=u->caret;
    if(u->first>c)u->first=c;
    if(u->first==c && c){int before;u->first=line_start(c,n,&before);}
    int i=0,p=u->first;
    for(;;){
        int next=next_line(p,n);
        int newline=next>p && scratch[next-1]=='\n';
        if(c<next || (next==n && !newline))break;
        p=next;
        if(++i>=LINES9)u->first=next_line(u->first,n);
    }
    p=u->first;
    for(int j=0;j<LINES9;j++){
        int end=next_line(p,n),newline=end>p && scratch[end-1]=='\n';
        int l=end-p-newline;
        char line[COLS9+1];copy(line,scratch+p,l);line[l]=0;
        int y=139+23*j;
        text(84,y,2,PEARL,line);
        if(c>=p && (c<end || (end==n && !newline)) && !(u->frame&32))
            box(82+12*(c-p),y-2,2,18,HONEY);
        if(end==n && !newline)break;
        p=end;
    }
    hit(u,67,128,666,199,POINT);
    if(u->reader){
        button9(u,84,355,175,46,K_UP,"UP",0);
        button9(u,274,355,175,46,K_DOWN,"DOWN",0);
        button9(u,464,355,238,46,ESC,"ESC  /  FILES",1);
        footer9("C SOURCE  /  UP AND DOWN TO SCROLL");
    }else if(u->mouse){
        keyboard9(u);
        button9(u,68,470,123,32,K_UP,"UP",0);
        button9(u,199,470,123,32,K_DOWN,"DOWN",0);
        button9(u,330,470,123,32,K_LEFT,"LEFT",0);
        button9(u,461,470,123,32,K_RIGHT,"RIGHT",0);
        button9(u,592,470,140,32,TAB+FILES,"OPEN",0);
    }else{
        text(83,365,2,0xacf,"ARROWS   MOVE     ENTER   NEW LINE");
        text(83,403,2,0xacf,"ESC      SAVE OR LEAVE     DEL   BACKSPACE");
        footer9("OPEN A SAVED NOTE IN FILES  /  DESKTOP KEY 5");
    }
}
static void note_action(Ui9 *u,int k){
    int n=u->note_len,c=u->caret;
    if(k==SAVE_NOTE){save9(u);return;}
    if(k==SHIFT)u->shift^=1;
    if(k==K_LEFT && c)c--;
    if(k==K_RIGHT && c<n)c++;
    if(k==POINT){
        int p=u->first,rows=clamp9((u->my-135)/23,0,LINES9-1);
        while(rows--)p=next_line(p,n);
        c=at_col(p,(u->mx-78)/12,n);
    }
    if(k==K_UP || k==K_DOWN){
        int prior,start=line_start(c,n,&prior),p=next_line(start,n);
        if(k==K_UP)c=at_col(prior,c-start,n);
        if(k==K_DOWN && start<n && (p<n || scratch[p-1]=='\n'))c=at_col(p,c-start,n);
    }
    if(k==8 && c){
        c--;n--;u->dirty=1;
        for(int i=c;i<n;i++)scratch[i]=scratch[i+1];
    }
    if((k>=32 && k<127) || k==ENTER){
        if(n==FILE_MAX_S1){u->message="FULL";return;}
        for(int i=n;i>c;i--)scratch[i]=scratch[i-1];
        scratch[c++]=k;n++;u->dirty=1;
    }
    u->caret=c;u->note_len=n;
}
