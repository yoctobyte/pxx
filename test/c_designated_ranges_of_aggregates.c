#include <stdio.h>
struct i{const char*s;int v;double d;unsigned f:3,g:5;}; int za,zb;
struct i a[]={[0 ... 2]={"x",1,2.5,3,4},[1].s="y",[2].s=0,[1].v=0};
const char*p[]={[0 ... 3]="q",[1]=0,[2]="r"}; int*ip[]={[0 ... 2]=&za,[1]=&zb,[2]=0};
struct i b[2]={[0 ... 1].v=4,[0 ... 1].s="w"};
int m[3][2]={[0 ... 2]={1,2},[1]={3}}; char cs[][4]={[0 ... 2]="abc",[1]="z"};
struct o{struct i in[2];union{int u;char c[4];};int last;} o={.in={{"a",1},{"b",2}},.in[1]={.v=9},.u=0x01020304,.c={5},.last=3};
struct big{int t[300];} bg={.t={[0 ... 299]=1},.t={[5]=2}};
int (*fn[])(const char*)={[0 ... 1]=puts,[1]=0};
int cnt[]={[2 ... 4]=1,2}; struct i sz[]={[1 ... 3]={"k"},{"l"}};
#define PI(e) printf("%s %d %g %d %d;",(e).s?(e).s:"-",(e).v,(e).d,(e).f,(e).g)
int main(void){ struct i la[]={[0 ... 2]={"x",1,2.5,3,4},[1]={.f=7},[2].s=0}; int lm[3][2]={[0 ... 2]={1,2},[1]={3}};
 for(int k=0;k<3;k++){PI(a[k]);PI(la[k]);} puts(""); PI(b[0]);PI(b[1]);puts("");
 printf("%s %s %s %d%d%d\n",p[0],p[1]?p[1]:"-",p[2],ip[0]==&za,ip[1]==&zb,ip[2]==0);
 printf("%d%d%d%d %d%d%d%d %s %s\n",m[0][0],m[1][0],m[1][1],m[2][1],lm[0][0],lm[1][0],lm[1][1],lm[2][1],cs[0],cs[1]);
 PI(o.in[0]);PI(o.in[1]);printf("%x %d\n",o.u,o.last); printf("%d %d %d\n",bg.t[4],bg.t[5],bg.t[299]);
 printf("%d %d\n",fn[0]==puts,fn[1]==0); printf("%zu %d %zu %s\n",sizeof cnt/4,cnt[5],sizeof sz/sizeof*sz,sz[4].s); return 0; }
