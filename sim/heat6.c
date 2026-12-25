#define main regression_main
#include "lab_host.c"
#undef main
// Directly run the production C kernel. Dump every 16-bit temperature.
int main(int argc,char**argv){
    assert(argc==2);
    FILE *out=fopen(argv[1],"wb");assert(out);
    for(int id=0;id<24;id++){
        memset(&m,0,sizeof m);
        m.rng=(0x6d2b79f5u^65537u)^(id==23?0x354a079du:0u);
        m.p.v[0]=id==20?-1:id==21?1:0;
        m.p.v[1]=id<9?id+1:5;
        m.p.v[2]=(id>=9 && id<20)?id-8:6;
        for(int t=0;t<180;t++){
            fire_step(&m);
            assert(fwrite(m.data.grid[0],sizeof(short),W*H,out)==W*H);
            m.step++;
        }
    }
    return fclose(out);
}
