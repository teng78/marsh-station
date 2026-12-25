#define main oldlab
#include "lab_host.c"
#undef main
int main(void){
 init_saved(&s);
 start(0);u.mode=EDIT;
 for(int c=32;c<=126;c++)e.text[c-32]=c;
 e.text[95]=0;e.len=95;e.error=BAD_CHAR;
 render("punct");
 type(0,"0,1,-25,789");render("short");
 for(int i=1;i<=5;i++){u.mode=MENU;u.intro=i;render("wipe%d",i);}
 for(int i=0;i<=6;i++){start(i);u.mode=MENU;u.mouse=1;u.px=118;u.py=120+i*62;render("hover%d",i);}
 for(int i=3;i<=5;i++){start(i);for(int j=0;j<80;j++)next();u.paused=1;render("pause%d",i);}
 return 0;
}
