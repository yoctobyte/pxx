/* pointers to functions whose result is a pointer to an array or to a function */
#include <stdio.h>
int a[2][3]={{1,2,3},{4,5,6}}; short b3[2][2][4]={{{1,2,3,4},{5,6,7,8}},{{9,10,11,12},{13,14,15,16}}};
struct P{int x,y;}; struct P ps[2][2]={{{1,2},{3,4}},{{5,6},{7,8}}};
int (*get(int i))[3]{return a+i;}
short (*get3(void))[2][4]{return b3;}
struct P (*getp(int i))[2]{return ps+i;}
double x1(double d){return d+1;} int x2(int i){return i*2;}
double (*pick(int d,double e))(double){return d>2&&e>1?x1:0;}
int (*(*pick2(char c))(int))[3]{return c=='g'?get:0;}
typedef int (*Row)[3]; typedef double (*H)(double); typedef H (*HF)(int,double);
int (*(*fp)(int))[3]=get; static int (*(*fz)(int))[3]; short (*(*fp3)(void))[2][4]=get3; struct P (*(*fpp)(int))[2]=getp;
double (*(*pp)(int,double))(double)=pick; typedef int (*(*FT)(int))[3]; HF hf=pick; int (*(*(*pk)(char))(int))[3]=pick2;
struct S{int k;int (*(*m)(int))[3];int (*(*ar[2])(int))[3];double (*(*h)(int,double))(double);H (*h2)(int,double);};
struct S gs={9,get,{get,get},pick,pick};
int use(int (*(*q)(int))[3],double (*(*h)(int,double))(double)){return (*q(1))[2]+q(0)[1][0]+(int)h(3,2)(4.5);}
extern int (*(*ex)(int))[3]; int (*(*ex)(int))[3]=get;
void sgn(void (*(*s)(int,void(*)(int)))(int)){printf("%d\n",s==0);}
int main(void){
 int (*(*l)(int))[3]=get; static int (*(*sl)(int))[3]=get; FT t=get; Row (*r)(int)=get; struct S s={1,get,{get,get},pick,pick}, *sp=&s; double (*(*lp)(int,double))(double)=pick;
 fz=get; void *v=(void*)get, *w=(void*)pick;
 printf("%d %d %d %zu\n",(*fp(1))[0],fp(0)[1][1],(*(*fz)(1))[2],sizeof *fp(0));
 printf("%d %zu %zu %d\n",fp3()[1][1][2],sizeof *fp3(),sizeof (*fp3())[0],(*(fp3()+1))[0][3]);
 printf("%d %d\n",fpp(0)[1][1].y,(*fpp(1))[0].x);
 printf("%g %g %g %g\n",pp(3,2.5)(4),(*(*lp)(3,2))(1.5),hf(4,2)(1),lp(5,1.5)(0.25));
 printf("%d %d %d %d\n",l(0)[1][1],sl(1)[0][2],(*t(1))[1],r(0)[1][0]);
 printf("%d %d %d %g %g\n",(*s.m(0))[2],s.ar[1](0)[1][2],sp->m(0)[1][0],sp->h(3,3)(7),sp->h2(3,3)(8));
 printf("%d %d %d\n",(*gs.m(1))[1],gs.ar[0](0)[1][1],use(get,pick));
 printf("%d %d\n",(*((int (*(*)(int))[3])v)(1))[0],pk('g')(0)[1][2]);
 printf("%g\n",((double (*(*)(int,double))(double))w)(3,3)(9)); 
 printf("%d %zu %zu %zu\n",ex(0)[1][0],sizeof(int (*(*)(int))[3]),sizeof *(r(0)+1),sizeof(*l(0))/sizeof(**l(0)));
 Row q=l(0)+1; printf("%d %d %ld\n",(*q)[0],(*(l(0)+1))[2],(long)(l(1)-l(0))); sgn(0); (void)x2; return 0; }
