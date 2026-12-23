#include <stdio.h>
#include <stdarg.h>
typedef int v8 __attribute__((vector_size(32)));
typedef double d4 __attribute__((vector_size(32)));
typedef int v16 __attribute__((vector_size(64)));
struct s1 { v8 v; }; struct s2 { int k; v8 v; };
int f1(v8 a); int f2(int k, v8 a, int j, v8 b); int f3(int a,int b,int c,int d,int e,int f,int g, v8 v, int h);
double f4(double x, d4 a, int j); v8 f5(v8 a, int k); struct s1 f6(struct s1 a, int k); int f7(int g, struct s2 a, int k);
int f8(int n, ...); int f9(int k, v16 a, int j); v16 f10(v16 a, int k);
struct __attribute__((aligned(64))) s3 { int k[20]; };
struct big { long l[5]; };
int f11(int a,int b,int c,int d,int e,int f,int g, struct s3 s, int h, v8 v, int i);
int f12(v8 a, int n, ...); int f13(struct big b, int n, ...); int f14(int a,int b,int c,int d,int e,int f,int g, v8 v, ...);
int f15(int (*fp)(int,int,int,int,int,int,int,v8,int), v8 v);
int f16(int n, ...);
struct dd { double x, y; }; struct ll { long a, b; }; struct ld { long a; double b; }; struct c3 { char c[3]; };
long f17(struct dd p, struct ld q, int n, ...); long f18(struct ll a, struct ll b, int c, struct ll d, int n, ...);
struct big f19(struct c3 c, long double x, long i, int n, ...); double f20(double a, float b, struct dd c, struct dd d, struct dd e, double f, struct dd g, int n, ...);
int al(void *p, int n){ return ((unsigned long)p & (n-1)) != 0; }
int f1(v8 a){ return a[0]+a[7]*10; }
int f2(int k, v8 a, int j, v8 b){ return k+a[1]*10+j*100+b[6]*1000; }
int f3(int a,int b,int c,int d,int e,int f,int g, v8 v, int h){ return a+b+c+d+e+f+g*10+v[3]*100+h*1000; }
double f4(double x, d4 a, int j){ return x+a[3]*10+j*100; }
v8 f5(v8 a, int k){ return a+k; }
struct s1 f6(struct s1 a, int k){ a.v[2]+=k; return a; }
int f7(int g, struct s2 a, int k){ return g+a.k*10+a.v[5]*100+k*1000; }
int f8(int n, ...){ va_list ap; va_start(ap,n); int r=va_arg(ap,int); v8 v=va_arg(ap,v8); int q=va_arg(ap,int); struct s1 s=va_arg(ap,struct s1); va_end(ap); return r+v[4]*10+q*100+s.v[1]*1000; }
int f9(int k, v16 a, int j){ return k+a[15]*10+j*1000; }
v16 f10(v16 a, int k){ return a*k; }
int f11(int a,int b,int c,int d,int e,int f,int g, struct s3 s, int h, v8 v, int i){ return a+f+g*10+s.k[19]*100+h*1000+v[7]*10000+i*100000; }
int f12(v8 a, int n, ...){ va_list ap; va_start(ap,n); int r=0,i; for(i=0;i<n;i++) r=r*2+va_arg(ap,int); v8 v=va_arg(ap,v8); va_end(ap); return r+a[7]*1000+v[0]*10000; }
int f13(struct big b, int n, ...){ va_list ap; va_start(ap,n); int r=0,i; for(i=0;i<n;i++) r=r*2+va_arg(ap,int); va_end(ap); return r+b.l[4]*1000; }
int f14(int a,int b,int c,int d,int e,int f,int g, v8 v, ...){ va_list ap; va_start(ap,v); int r=va_arg(ap,int); double x=va_arg(ap,double); va_end(ap); return r+(int)x*10+v[2]*100+g*1000; }
int f15(int (*fp)(int,int,int,int,int,int,int,v8,int), v8 v){ int q[3]={1,2,3}; return fp(1,1,1,1,1,1,q[2],v,9); }
int f16(int n, ...){ va_list ap; va_start(ap,n); struct s3 s=va_arg(ap,struct s3); int k=va_arg(ap,int); v16 w=va_arg(ap,v16); va_end(ap); return s.k[3]+k*10+w[15]*100; }
long f17(struct dd p, struct ld q, int n, ...){ va_list ap; va_start(ap,n); long r=0; double x=0; int i; for(i=0;i<n;i++){ r=r*3+va_arg(ap,int); x=x*2+va_arg(ap,double); r+=va_arg(ap,struct ll).b; } va_end(ap); return r*1000+(long)(x*10+p.y+q.b)+q.a; }
long f18(struct ll a, struct ll b, int c, struct ll d, int n, ...){ va_list ap; va_start(ap,n); long r=0; double x=0; int i; for(i=0;i<n;i++){ r=r*3+va_arg(ap,int); x=x*2+va_arg(ap,double); r+=va_arg(ap,struct ll).b; } va_end(ap); return r*1000+(long)(x*10)+a.a+b.b+c+d.a*7+d.b; }
struct big f19(struct c3 c, long double x_, long k, int n, ...){ va_list ap; va_start(ap,n); long r=0; double x=0; int i; for(i=0;i<n;i++){ r=r*3+va_arg(ap,int); x=x*2+va_arg(ap,double); r+=va_arg(ap,struct ll).b; } va_end(ap); struct big b={{r,(long)x,c.c[2],(long)x_,(long)k}}; return b; }
double f20(double a, float b, struct dd c, struct dd d, struct dd e, double f, struct dd g, int n, ...){ va_list ap; va_start(ap,n); long r=0; double x=0; int i; for(i=0;i<n;i++){ r=r*3+va_arg(ap,int); x=x*2+va_arg(ap,double); r+=va_arg(ap,struct ll).b; } va_end(ap); return r*1000+x*10+a+b+c.y+d.x+e.y+f+g.x*3+g.y; }
int main(void){ v8 a={1,2,3,4,5,6,7,8}, b={8,7,6,5,4,3,2,1}; d4 d={1,2,3,4}; struct s1 s={a}; struct s2 t={3,b}; v16 w={0}; w[15]=9; w[2]=5;
 printf("f1 %d\n",f1(a)); printf("f2 %d\n",f2(1,a,2,b)); printf("f3 %d\n",f3(1,2,3,4,5,6,7,a,8)); printf("f4 %g\n",f4(.5,d,3));
 v8 r=f5(a,10); printf("f5 %d %d\n",r[0],r[7]); struct s1 z=f6(s,5); printf("f6 %d %d\n",z.v[2],z.v[7]); printf("f7 %d\n",f7(1,t,2));
 printf("f8 %d\n",f8(0,1,a,2,s)); printf("f9 %d\n",f9(1,w,2)); v16 y=f10(w,3); printf("f10 %d %d\n",y[15],y[2]); struct s3 u={0}; u.k[19]=7; u.k[3]=4; struct big g={{1,2,3,4,5}};
 printf("f11 %d\n",f11(1,2,3,4,5,6,7,u,8,a,9)); printf("f12 %d\n",f12(a,7,1,2,3,4,5,6,7,b)); printf("f13 %d\n",f13(g,8,1,0,1,1,0,1,1,1));
 printf("f14 %d\n",f14(1,2,3,4,5,6,7,a,3,4.0)); printf("f15 %d\n",f15(f3,b)); printf("f16 %d\n",f16(0,u,5,w)); 
 printf("nested %d\n",f3(1,2,3,4,5,6,f3(1,2,3,4,5,6,7,b,1),a,f1(b))); struct dd p={1,2}; struct ll l={3,4}, m={5,6}; struct ld q={7,8}; struct c3 c={{1,2,3}};
#define T 1,1.5,l,2,2.5,m,3,3.5,l,4,4.5,m,5,5.5,l
 printf("f17 %ld\n",f17(p,q,5,T)); printf("f18 %ld\n",f18(l,m,1,l,5,T)); struct big o=f19(c,2.5L,9,5,T); printf("f19 %ld %ld %ld %ld %ld\n",o.l[0],o.l[1],o.l[2],o.l[3],o.l[4]);
 printf("f20 %g\n",f20(1,2,p,p,p,3,p,5,T)); return 0; }
