#include "runtime.h"
unsigned sorting(void) {
    volatile int a[]={12,-4,7,0,19,7,-9,3};
    for(int i=1;i<8;i++) {
        int key=a[i],j=i;
        while(j>0 && a[j-1]>key) { a[j]=a[j-1]; j--; }
        a[j]=key;
    }
    const int want[]={-9,-4,0,3,7,7,12,19};
    unsigned ok=1;
    for(int j=0;j<8;j++) {
        if(j) c_putstr(" ");
        c_putint(a[j]);
        if(a[j]!=want[j]) ok=0;
    }
    c_newline();
    return ok;
}
