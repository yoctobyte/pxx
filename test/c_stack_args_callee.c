#include "c_stack_args.h"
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
struct big f19(struct c3 c, long double x_, __int128 k, int n, ...){ va_list ap; va_start(ap,n); long r=0; double x=0; int i; for(i=0;i<n;i++){ r=r*3+va_arg(ap,int); x=x*2+va_arg(ap,double); r+=va_arg(ap,struct ll).b; } va_end(ap); struct big b={{r,(long)x,c.c[2],(long)x_,(long)(k>>64)}}; return b; }
double f20(double a, float b, struct dd c, struct dd d, struct dd e, double f, struct dd g, int n, ...){ va_list ap; va_start(ap,n); long r=0; double x=0; int i; for(i=0;i<n;i++){ r=r*3+va_arg(ap,int); x=x*2+va_arg(ap,double); r+=va_arg(ap,struct ll).b; } va_end(ap); return r*1000+x*10+a+b+c.y+d.x+e.y+f+g.x*3+g.y; }
