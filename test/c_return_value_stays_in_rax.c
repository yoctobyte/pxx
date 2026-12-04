/* C return e; with the value still in rax: the store to the result slot and
 * the epilogue's reload are cut, rax is re-extended to the return type (or
 * left alone after an in-range constant). Every integer width and
 * signedness, _Bool, pointers, returns from loops, switch, cleanup() and VLA
 * bodies. Expected output: gcc -O2.
 * feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc */
#include <stdio.h>
#include <stdlib.h>
typedef unsigned long UL;
__attribute__((noinline)) signed char sc(int x){ if (x>0) return x*100; return -x; }
__attribute__((noinline)) unsigned char uc(int x){ if (x>0) return x*100; return x-1; }
__attribute__((noinline)) short ss(int x){ if (x&1) return x*3000; return -x*7; }
__attribute__((noinline)) unsigned short us(int x){ return x*-3001; }
__attribute__((noinline)) int si(long x){ if (x<0) return x*0x10001; return (int)(x<<20); }
__attribute__((noinline)) unsigned ui(long x){ return x*0x10001 + 0xF0000000u; }
__attribute__((noinline)) long sl(long x){ if (x) return x*-77; return 5; }
__attribute__((noinline)) UL ul(UL x){ return x - 3; }
__attribute__((noinline)) _Bool bo(int x){ return x & 6; }
__attribute__((noinline)) int *pp(int *p,int k){ if (k) return p+k; return 0; }
__attribute__((noinline)) int lp(int n){ int s=0; for(int i=0;i<n;i++){ s+=i; if (s>20) return s; } return -s; }
__attribute__((noinline)) int sw(int k){ switch(k){case 1: return 11; case 2: return -22; default: break;} return k*2; }
static void cl(int *p){ (*p)++; }
int gcount;
__attribute__((noinline)) int cu(int k){ int __attribute__((cleanup(cl))) z = k; if (k>3) return z+1; gcount += z; return z-1; }
__attribute__((noinline)) int vl(int n){ int a[n]; for(int i=0;i<n;i++) a[i]=i*i; if (n>2) return a[n-1]; return a[0]-9; }
__attribute__((noinline)) char *ret_str(int k){ static char b[8]="abc"; return k? b+1 : b; }
__attribute__((noinline)) int nested(int k){ int r; return r = k*3, r+1; }
/* the end of these is reachable, or a jump: the fall-through epilogue is
   kept (vfall, lab's label) or skipped (loopend, swend) correctly */
__attribute__((noinline)) void vfall(int k){ if (k) { gcount += k; return; } gcount -= 1; }
__attribute__((noinline)) int lab(int k){ if (k>2) goto out; return k; out: return -k; }
__attribute__((noinline)) int loopend(int k){ for(;;){ if (k>5) return k; k++; } }
__attribute__((noinline)) int swend(int k){ switch(k){ case 0: return 1; default: return 2; } }
__attribute__((noinline)) int tailgoto(int k){ int r = k; if (k > 4) goto done; r *= 3; done: return r + 1; }
int main(void){ int arr[4]; unsigned h=0; 
 for (int x=-300; x<300; x+=7){ h=h*33+sc(x); h=h*33+uc(x); h=h*33+ss(x); h=h*33+us(x); h=h*33+si(x); h=h*33+ui(x); h=h*33+(unsigned)sl(x); h=h*33+(unsigned)(ul(x)>>3); h=h*33+bo(x); { int *q=pp(arr,x&3); h=h*33+(q? (unsigned)(q-arr) : 99u); } }
 for (int k=0;k<10;k++){ h=h*33+lp(k); h=h*33+sw(k); h=h*33+cu(k); h=h*33+vl(k+1); h=h*33+*ret_str(k&1); h=h*33+nested(k); vfall(k&1); h=h*33+lab(k); h=h*33+loopend(k); h=h*33+swend(k); h=h*33+tailgoto(k); }
 printf("%u %ld %d\n", h, sl(-3), gcount); return 0; }
