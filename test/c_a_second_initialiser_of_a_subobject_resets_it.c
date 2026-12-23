#include <stdio.h>
struct e{int a,b;int c[2];const char*s;}; struct n{int k;struct e e;};
#define TAB { [0 ... 4] = {.a=1,.b=2,.c={3,4},.s="d"}, [2] = {.b=5}, [3].b = 6, [4] = {7} }
#define NN { .k=1, .e={1,2,{3,4},"q"}, .e={.b=9} }
#define NP { .k=1, .e={1,2,{3,4},"q"}, .e.b=9 }
#define NQ { .e.c[1]=5, .e.c={8}, .k=2 }
struct e g[]=TAB; struct n gn=NN, gp=NP, gq=NQ; int gi[]={[0 ... 3]=7,[1]=8}; int gm[2][2]={{1,2},{3,4},[0]={5}};
char gs[2][4]={"abc","de",[0]="z"};
static void pe(const struct e*p){ printf("%d %d %d %d %s;",p->a,p->b,p->c[0],p->c[1],p->s?p->s:"-"); }
int main(void){ int x=1;
 struct e l[]=TAB; static struct e t[]=TAB; struct n ln=NN, lp=NP, lq=NQ; int li[]={[0 ... 3]=7,[1]=8}; int lm[2][2]={{1,2},{3,4},[0]={5}}; char ls[2][4]={"abc","de",[0]="z"};
 struct e lv[3]={[0 ... 2]={x,x,{x,x},"v"},[1]={.b=x+1}};
 for(int i=0;i<5;i++){pe(g+i);pe(l+i);pe(t+i);puts("");}
 pe(&gn.e);pe(&ln.e);pe(&gp.e);pe(&lp.e);pe(&gq.e);pe(&lq.e);puts("");
 for(int i=0;i<3;i++)pe(lv+i); puts("");
 printf("%d%d %d%d %d%d %d%d\n",gi[1],gi[2],li[1],li[2],gm[0][0],gm[0][1],lm[0][0],lm[0][1]);
 printf("%d%d%d %d%d%d\n",gs[0][0],gs[0][1],gs[0][2],ls[0][0],ls[0][1],ls[0][2]);
 struct n c=(struct n)NN; pe(&c.e); struct n*q=&(struct n)NQ; pe(&q->e); puts("");
 return 0; }
