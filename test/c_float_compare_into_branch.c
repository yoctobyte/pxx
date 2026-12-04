/* x86-64 float compare-into-branch: ucomisd + jcc, no setcc. Every relation,
 * double and float and mixed int/double, against NaN, +-0 and infinity, in
 * if/while/do/for conditions. Expected output: gcc -O0 and clang -O2 (they
 * agree; gcc -O2 folds !(a==b) on a NaN differently and is not the reference).
 * feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc */
#include <stdio.h>
#include <math.h>
static int t(double a,double b){ int r=0;
 if (a==b) r|=1; if (a!=b) r|=2; if (a<b) r|=4; if (a<=b) r|=8; if (a>b) r|=16; if (a>=b) r|=32;
 if (!(a==b)) r|=64; if (!(a<b)) r|=128; return r; }
static int tf(float a,float b){ int r=0;
 if (a==b) r|=1; if (a!=b) r|=2; if (a<b) r|=4; if (a<=b) r|=8; if (a>b) r|=16; if (a>=b) r|=32; return r; }
static int mi(double a,int b){ int r=0; if (a<b) r|=1; if (b<=a) r|=2; if (a==b) r|=4; if (b!=a) r|=8; return r; }
/* loop back edges branch on `(cmp) == 0` peeled to a jump-if-TRUE */
static int loops(double a, double b, long i, unsigned long u){ int n=0;
 do { n++; a += 1.0; } while (a < b && n < 20);
 do { n++; a -= 0.5; } while (a >= b && n < 40);
 do { n++; b += 2.0; } while (!(a < b) && n < 60);
 do { n++; } while (a == b && n < 70);
 do { n++; b = a; } while (a != b && n < 80);
 for (long k = i; k <= 3; k++) n += 2;
 for (unsigned long w = u; w < 4; w++) n += 3;
 for (long k = i; k > -2; k--) n += 5;
 while (!(i >= 7)) { i++; n++; }
 while (!(u > 6)) { u++; n++; }
 return n; }
int main(void){ double v[]={-1.5,0.0,-0.0,2.0,NAN,INFINITY}; int n=6,i,j,k=0; unsigned h=0;
 for(i=0;i<n;i++)for(j=0;j<n;j++){ h=h*31+t(v[i],v[j]); h=h*31+tf((float)v[i],(float)v[j]); h=h*31+mi(v[i],j-2); }
 while (v[k] < 2.0) k++;
 do { k--; } while (v[k] != 0.0 && k>0);
 for (double d=0; d<3; d+=0.5) h+= (unsigned)(d*2);
 for(i=0;i<n;i++)for(j=0;j<n;j++) h=h*31+loops(v[i],v[j],j-3,(unsigned long)(i*j)-1+(i>3));
 printf("%u %d\n",h,k); for(i=0;i<n;i++)for(j=0;j<n;j++) printf("%d,%d: %d %d %d\n",i,j,t(v[i],v[j]),tf((float)v[i],(float)v[j]),mi(v[i],j-2)); return 0; }
