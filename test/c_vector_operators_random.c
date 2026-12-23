/* the GNU vector operators on every 16-byte element type, instructions on
   x86-64: random expressions, all six comparisons; the output is gcc's
   (-fwrapv) */
#include <stdio.h>
#include <string.h>
typedef char vc __attribute__((vector_size(16)));
typedef signed char vsc __attribute__((vector_size(16)));
typedef unsigned char vuc __attribute__((vector_size(16)));
typedef short vs __attribute__((vector_size(16)));
typedef unsigned short vus __attribute__((vector_size(16)));
typedef int vi __attribute__((vector_size(16)));
typedef unsigned vu __attribute__((vector_size(16)));
typedef long vl __attribute__((vector_size(16)));
typedef unsigned long vul __attribute__((vector_size(16)));
typedef float vf __attribute__((vector_size(16)));
typedef double vd __attribute__((vector_size(16)));
static void show(const char*n,const void*p){const unsigned char*b=p;int i;printf("%s ",n);for(i=0;i<16;i++)printf("%02x",b[i]);puts("");}
static unsigned sd=42446; static unsigned rnd(void){sd=sd*1103515245u+12345u;return sd>>16;}
static const unsigned char edge[]={0,0x80,0x7f,0xff,1,0};
static void mk(void*a,void*b);
static void mkf(float*a,float*b){int i;for(i=0;i<4;i++){a[i]=(int)(rnd()%9)-4;b[i]=rnd()%3?(int)(rnd()%9)-4:a[i];}}
static void mkd(double*a,double*b){int i;for(i=0;i<2;i++){a[i]=(int)(rnd()%9)-4;b[i]=rnd()%3?(int)(rnd()%9)-4:a[i];}}
#define RR(T,F,N,M) { T a, b, c; M; c = F(a, b, &b, rnd() & 7); show(N, &c); show(" p", &b); }
static vc gc;
static vsc gsc;
static vuc guc;
static vs gs;
static vus gus;
static vi gi;
static vu gu;
static vl gl;
static vul gul;
static vf gf;
static vd gd;
static  vc fc0(vc a, vc b, vc *p, int sh)
{
  vc r = (a + (b & (*p)));
  int i; for (i = 0; i < 3; i++) { r = (a - ((vc)(a == (*p)))); a = r; }
  r += (a + b);
  return r;
}
static  vc fc1(vc a, vc b, vc *p, int sh)
{
  vc r = ((a - ((vc)((vc)(*p)) >> 4)) ^ ((vc)((vc)((*p) * (*p))) >> (sh & 7)));
  int i; for (i = 0; i < 3; i++) { r = ((-a) ^ gc); a = r; }
  return r;
}
static __inline__ vc fc2(vc a, vc b, vc *p, int sh)
{
  vc r = ((((vc)((vc)(*p)) >> 4) | ((vc)((vc)(*p)) >> (sh & 7))) - (((*p) + b) ^ b));
  int i; for (i = 0; i < 3; i++) { r = (~gc); a = r; }
  *p = a;
  return r;
}
static void cc(vc a, vc b)
{
  { __typeof__(a == b) r = a == b; show("c ==", &r); }
  { __typeof__(a != b) r = a != b; show("c !=", &r); }
  { __typeof__(a < b) r = a < b; show("c <", &r); }
  { __typeof__(a <= b) r = a <= b; show("c <=", &r); }
  { __typeof__(a > b) r = a > b; show("c >", &r); }
  { __typeof__(a >= b) r = a >= b; show("c >=", &r); }
}
static __inline__ vsc fsc0(vsc a, vsc b, vsc *p, int sh)
{
  vsc r = ((-((*p) + 62)) | 60);
  int i; for (i = 0; i < 3; i++) { r = (gsc - (~b)); a = r; }
  return r;
}
static __inline__ vsc fsc1(vsc a, vsc b, vsc *p, int sh)
{
  vsc r = ((vsc)(((~gsc) - 67) == ((~gsc) - (gsc + gsc))));
  int i; for (i = 0; i < 3; i++) { r = b; a = r; }
  r *= (-gsc);
  return r;
}
static  vsc fsc2(vsc a, vsc b, vsc *p, int sh)
{
  vsc r = (gsc & (*p));
  int i; for (i = 0; i < 3; i++) { r = ((vsc)((-b) >= ((vsc)((vsc)(*p)) >> 0))); a = r; }
  return r;
}
static void csc(vsc a, vsc b)
{
  { __typeof__(a == b) r = a == b; show("sc ==", &r); }
  { __typeof__(a != b) r = a != b; show("sc !=", &r); }
  { __typeof__(a < b) r = a < b; show("sc <", &r); }
  { __typeof__(a <= b) r = a <= b; show("sc <=", &r); }
  { __typeof__(a > b) r = a > b; show("sc >", &r); }
  { __typeof__(a >= b) r = a >= b; show("sc >=", &r); }
}
static  vuc fuc0(vuc a, vuc b, vuc *p, int sh)
{
  vuc r = (((~guc) * 75) * (-(b & a)));
  return r;
}
static  vuc fuc1(vuc a, vuc b, vuc *p, int sh)
{
  vuc r = (b | 65);
  return r;
}
static __inline__ vuc fuc2(vuc a, vuc b, vuc *p, int sh)
{
  vuc r = ((((*p) * (*p)) | 10) - 86);
  r -= ((vuc)((*p) == guc));
  return r;
}
static void cuc(vuc a, vuc b)
{
  { __typeof__(a == b) r = a == b; show("uc ==", &r); }
  { __typeof__(a != b) r = a != b; show("uc !=", &r); }
  { __typeof__(a < b) r = a < b; show("uc <", &r); }
  { __typeof__(a <= b) r = a <= b; show("uc <=", &r); }
  { __typeof__(a > b) r = a > b; show("uc >", &r); }
  { __typeof__(a >= b) r = a >= b; show("uc >=", &r); }
}
static  vs fs0(vs a, vs b, vs *p, int sh)
{
  vs r = ((((vs)((vs)gs) << 7) + gs) + (b + 36));
  r += (a | a);
  return r;
}
static  vs fs1(vs a, vs b, vs *p, int sh)
{
  vs r = (a * ((gs | a) - ((vs)((vs)b) >> (b & 7))));
  int i; for (i = 0; i < 3; i++) { r = (~(gs ^ a)); a = r; }
  return r;
}
static __inline__ vs fs2(vs a, vs b, vs *p, int sh)
{
  vs r = ((vs)(((b & b) - ((vs)(b <= gs))) > (*p)));
  r += ((vs)((vs)b) >> ((*p) & 7));
  *p = gs;
  return r;
}
static void cs(vs a, vs b)
{
  { __typeof__(a == b) r = a == b; show("s ==", &r); }
  { __typeof__(a != b) r = a != b; show("s !=", &r); }
  { __typeof__(a < b) r = a < b; show("s <", &r); }
  { __typeof__(a <= b) r = a <= b; show("s <=", &r); }
  { __typeof__(a > b) r = a > b; show("s >", &r); }
  { __typeof__(a >= b) r = a >= b; show("s >=", &r); }
}
static  vus fus0(vus a, vus b, vus *p, int sh)
{
  vus r = ((*p) | gus);
  r += a;
  *p = (gus + b);
  return r;
}
static  vus fus1(vus a, vus b, vus *p, int sh)
{
  vus r = (((gus - 37) << ((a << ((*p) & 7)) & 7)) << (sh & 7));
  int i; for (i = 0; i < 3; i++) { r = (~(a << (sh & 7))); a = r; }
  r -= gus;
  return r;
}
static  vus fus2(vus a, vus b, vus *p, int sh)
{
  vus r = b;
  int i; for (i = 0; i < 3; i++) { r = ((b >> (a & 7)) << (sh & 7)); a = r; }
  return r;
}
static void cus(vus a, vus b)
{
  { __typeof__(a == b) r = a == b; show("us ==", &r); }
  { __typeof__(a != b) r = a != b; show("us !=", &r); }
  { __typeof__(a < b) r = a < b; show("us <", &r); }
  { __typeof__(a <= b) r = a <= b; show("us <=", &r); }
  { __typeof__(a > b) r = a > b; show("us >", &r); }
  { __typeof__(a >= b) r = a >= b; show("us >=", &r); }
}
static  vi fi0(vi a, vi b, vi *p, int sh)
{
  vi r = ((*p) & ((vi)((b - a) != (~gi))));
  r += (*p);
  return r;
}
static __inline__ vi fi1(vi a, vi b, vi *p, int sh)
{
  vi r = (gi + (gi & gi));
  r += (gi ^ 10);
  *p = (a ^ a);
  return r;
}
static __inline__ vi fi2(vi a, vi b, vi *p, int sh)
{
  vi r = (~gi);
  int i; for (i = 0; i < 3; i++) { r = (((*p) * gi) - 83); a = r; }
  r += (b & gi);
  return r;
}
static void ci(vi a, vi b)
{
  { __typeof__(a == b) r = a == b; show("i ==", &r); }
  { __typeof__(a != b) r = a != b; show("i !=", &r); }
  { __typeof__(a < b) r = a < b; show("i <", &r); }
  { __typeof__(a <= b) r = a <= b; show("i <=", &r); }
  { __typeof__(a > b) r = a > b; show("i >", &r); }
  { __typeof__(a >= b) r = a >= b; show("i >=", &r); }
}
static  vu fu0(vu a, vu b, vu *p, int sh)
{
  vu r = (a | ((b & (*p)) * ((*p) & a)));
  r *= (b & b);
  *p = (a ^ (*p));
  return r;
}
static __inline__ vu fu1(vu a, vu b, vu *p, int sh)
{
  vu r = ((vu)(((*p) ^ ((vu)(a > b))) == (*p)));
  r += (gu | gu);
  return r;
}
static  vu fu2(vu a, vu b, vu *p, int sh)
{
  vu r = gu;
  *p = (a * (*p));
  return r;
}
static void cu(vu a, vu b)
{
  { __typeof__(a == b) r = a == b; show("u ==", &r); }
  { __typeof__(a != b) r = a != b; show("u !=", &r); }
  { __typeof__(a < b) r = a < b; show("u <", &r); }
  { __typeof__(a <= b) r = a <= b; show("u <=", &r); }
  { __typeof__(a > b) r = a > b; show("u >", &r); }
  { __typeof__(a >= b) r = a >= b; show("u >=", &r); }
}
static __inline__ vl fl0(vl a, vl b, vl *p, int sh)
{
  vl r = (~((b ^ (*p)) - 64));
  r -= ((vl)((vl)b) << (sh & 7));
  *p = (~(*p));
  return r;
}
static __inline__ vl fl1(vl a, vl b, vl *p, int sh)
{
  vl r = (b & 94);
  int i; for (i = 0; i < 3; i++) { r = b; a = r; }
  r += (~(*p));
  return r;
}
static  vl fl2(vl a, vl b, vl *p, int sh)
{
  vl r = gl;
  int i; for (i = 0; i < 3; i++) { r = ((b | 12) - (*p)); a = r; }
  r -= gl;
  return r;
}
static void cl(vl a, vl b)
{
  { __typeof__(a == b) r = a == b; show("l ==", &r); }
  { __typeof__(a != b) r = a != b; show("l !=", &r); }
  { __typeof__(a < b) r = a < b; show("l <", &r); }
  { __typeof__(a <= b) r = a <= b; show("l <=", &r); }
  { __typeof__(a > b) r = a > b; show("l >", &r); }
  { __typeof__(a >= b) r = a >= b; show("l >=", &r); }
}
static __inline__ vul ful0(vul a, vul b, vul *p, int sh)
{
  vul r = (*p);
  int i; for (i = 0; i < 3; i++) { r = (((*p) * a) << (sh & 7)); a = r; }
  r *= gul;
  return r;
}
static __inline__ vul ful1(vul a, vul b, vul *p, int sh)
{
  vul r = a;
  int i; for (i = 0; i < 3; i++) { r = (((*p) & (*p)) - (*p)); a = r; }
  r *= (b * gul);
  return r;
}
static  vul ful2(vul a, vul b, vul *p, int sh)
{
  vul r = (((*p) & a) & ((a | gul) & a));
  *p = (*p);
  return r;
}
static void cul(vul a, vul b)
{
  { __typeof__(a == b) r = a == b; show("ul ==", &r); }
  { __typeof__(a != b) r = a != b; show("ul !=", &r); }
  { __typeof__(a < b) r = a < b; show("ul <", &r); }
  { __typeof__(a <= b) r = a <= b; show("ul <=", &r); }
  { __typeof__(a > b) r = a > b; show("ul >", &r); }
  { __typeof__(a >= b) r = a >= b; show("ul >=", &r); }
}
static  vf ff0(vf a, vf b, vf *p, int sh)
{
  vf r = (((-gf) + 1.5) * 1.5);
  r += b;
  return r;
}
static __inline__ vf ff1(vf a, vf b, vf *p, int sh)
{
  vf r = (gf * ((-gf) * 2));
  int i; for (i = 0; i < 3; i++) { r = (-a); a = r; }
  *p = (gf - a);
  return r;
}
static __inline__ vf ff2(vf a, vf b, vf *p, int sh)
{
  vf r = (gf - (-(a - b)));
  r += a;
  return r;
}
static void cf(vf a, vf b)
{
  { __typeof__(a == b) r = a == b; show("f ==", &r); }
  { __typeof__(a != b) r = a != b; show("f !=", &r); }
  { __typeof__(a < b) r = a < b; show("f <", &r); }
  { __typeof__(a <= b) r = a <= b; show("f <=", &r); }
  { __typeof__(a > b) r = a > b; show("f >", &r); }
  { __typeof__(a >= b) r = a >= b; show("f >=", &r); }
}
static __inline__ vd fd0(vd a, vd b, vd *p, int sh)
{
  vd r = gd;
  r -= (a + (*p));
  *p = ((*p) + 1.5);
  return r;
}
static  vd fd1(vd a, vd b, vd *p, int sh)
{
  vd r = (-(-(*p)));
  int i; for (i = 0; i < 3; i++) { r = b; a = r; }
  return r;
}
static  vd fd2(vd a, vd b, vd *p, int sh)
{
  vd r = a;
  r -= (gd * gd);
  *p = ((*p) * a);
  return r;
}
static void cd(vd a, vd b)
{
  { __typeof__(a == b) r = a == b; show("d ==", &r); }
  { __typeof__(a != b) r = a != b; show("d !=", &r); }
  { __typeof__(a < b) r = a < b; show("d <", &r); }
  { __typeof__(a <= b) r = a <= b; show("d <=", &r); }
  { __typeof__(a > b) r = a > b; show("d >", &r); }
  { __typeof__(a >= b) r = a >= b; show("d >=", &r); }
}
static void mk(void*a,void*b){unsigned char*x=a,*y=b;int i;for(i=0;i<16;i++){x[i]=rnd()&1?edge[rnd()%6]:rnd();y[i]=rnd()%3==0?x[i]:rnd()&1?edge[rnd()%6]:rnd();}
}
int main(void){int q;for(q=0;q<2;q++){
  RR(vc, fc0, "c0", mk(&a,&b))
  RR(vc, fc1, "c1", mk(&a,&b))
  RR(vc, fc2, "c2", mk(&a,&b))
  { vc a, b; mk(&a,&b); cc(a, b); }
  RR(vsc, fsc0, "sc0", mk(&a,&b))
  RR(vsc, fsc1, "sc1", mk(&a,&b))
  RR(vsc, fsc2, "sc2", mk(&a,&b))
  { vsc a, b; mk(&a,&b); csc(a, b); }
  RR(vuc, fuc0, "uc0", mk(&a,&b))
  RR(vuc, fuc1, "uc1", mk(&a,&b))
  RR(vuc, fuc2, "uc2", mk(&a,&b))
  { vuc a, b; mk(&a,&b); cuc(a, b); }
  RR(vs, fs0, "s0", mk(&a,&b))
  RR(vs, fs1, "s1", mk(&a,&b))
  RR(vs, fs2, "s2", mk(&a,&b))
  { vs a, b; mk(&a,&b); cs(a, b); }
  RR(vus, fus0, "us0", mk(&a,&b))
  RR(vus, fus1, "us1", mk(&a,&b))
  RR(vus, fus2, "us2", mk(&a,&b))
  { vus a, b; mk(&a,&b); cus(a, b); }
  RR(vi, fi0, "i0", mk(&a,&b))
  RR(vi, fi1, "i1", mk(&a,&b))
  RR(vi, fi2, "i2", mk(&a,&b))
  { vi a, b; mk(&a,&b); ci(a, b); }
  RR(vu, fu0, "u0", mk(&a,&b))
  RR(vu, fu1, "u1", mk(&a,&b))
  RR(vu, fu2, "u2", mk(&a,&b))
  { vu a, b; mk(&a,&b); cu(a, b); }
  RR(vl, fl0, "l0", mk(&a,&b))
  RR(vl, fl1, "l1", mk(&a,&b))
  RR(vl, fl2, "l2", mk(&a,&b))
  { vl a, b; mk(&a,&b); cl(a, b); }
  RR(vul, ful0, "ul0", mk(&a,&b))
  RR(vul, ful1, "ul1", mk(&a,&b))
  RR(vul, ful2, "ul2", mk(&a,&b))
  { vul a, b; mk(&a,&b); cul(a, b); }
  RR(vf, ff0, "f0", mkf((float*)&a,(float*)&b))
  RR(vf, ff1, "f1", mkf((float*)&a,(float*)&b))
  RR(vf, ff2, "f2", mkf((float*)&a,(float*)&b))
  { vf a, b; mkf((float*)&a,(float*)&b); cf(a, b); }
  RR(vd, fd0, "d0", mkd((double*)&a,(double*)&b))
  RR(vd, fd1, "d1", mkd((double*)&a,(double*)&b))
  RR(vd, fd2, "d2", mkd((double*)&a,(double*)&b))
  { vd a, b; mkd((double*)&a,(double*)&b); cd(a, b); }

}return 0;}
