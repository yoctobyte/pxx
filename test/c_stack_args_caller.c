#include "c_stack_args.h"
int main(void){ v8 a={1,2,3,4,5,6,7,8}, b={8,7,6,5,4,3,2,1}; d4 d={1,2,3,4}; struct s1 s={a}; struct s2 t={3,b}; v16 w={0}; w[15]=9; w[2]=5;
 printf("f1 %d\n",f1(a)); printf("f2 %d\n",f2(1,a,2,b)); printf("f3 %d\n",f3(1,2,3,4,5,6,7,a,8)); printf("f4 %g\n",f4(.5,d,3));
 v8 r=f5(a,10); printf("f5 %d %d\n",r[0],r[7]); struct s1 z=f6(s,5); printf("f6 %d %d\n",z.v[2],z.v[7]); printf("f7 %d\n",f7(1,t,2));
 printf("f8 %d\n",f8(0,1,a,2,s)); printf("f9 %d\n",f9(1,w,2)); v16 y=f10(w,3); printf("f10 %d %d\n",y[15],y[2]); struct s3 u={0}; u.k[19]=7; u.k[3]=4; struct big g={{1,2,3,4,5}};
 printf("f11 %d\n",f11(1,2,3,4,5,6,7,u,8,a,9)); printf("f12 %d\n",f12(a,7,1,2,3,4,5,6,7,b)); printf("f13 %d\n",f13(g,8,1,0,1,1,0,1,1,1));
 printf("f14 %d\n",f14(1,2,3,4,5,6,7,a,3,4.0)); printf("f15 %d\n",f15(f3,b)); printf("f16 %d\n",f16(0,u,5,w)); 
 printf("nested %d\n",f3(1,2,3,4,5,6,f3(1,2,3,4,5,6,7,b,1),a,f1(b))); struct dd p={1,2}; struct ll l={3,4}, m={5,6}; struct ld q={7,8}; struct c3 c={{1,2,3}};
#define T 1,1.5,l,2,2.5,m,3,3.5,l,4,4.5,m,5,5.5,l
 printf("f17 %ld\n",f17(p,q,5,T)); printf("f18 %ld\n",f18(l,m,1,l,5,T)); struct big o=f19(c,2.5L,((__int128)9<<64)|1,5,T); printf("f19 %ld %ld %ld %ld %ld\n",o.l[0],o.l[1],o.l[2],o.l[3],o.l[4]);
 printf("f20 %g\n",f20(1,2,p,p,p,3,p,5,T)); return 0; }
