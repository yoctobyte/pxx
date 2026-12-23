#include <stddef.h>
#include <stdio.h>
typedef float vec4[4]; enum{X=2};
struct P{int x,y;}; union U{int i;struct P p;double d;};
int fn(int v){static int n; return n+=v;}
int main(void){ int v=3;
 vec4 r[]={{1,2,3,4},{5}}; int a[2][3]={1,2,3,4}; int b[][2]={{1},{2,3},4,5}; int c[2][2][2]={{{1,2},{3}},{{4}}}; int d[2][3]={{v,v+1},[1][2]=v*2};
 const char*s[2][2]={{"a","b"},{"c"}}; char t[3][5]={"ab",{"cd"},{'e','f'}}; char u[][3]={"xy","zzz"}; double e[2][2]={{1,2.5},{v}}; int*p[2][2]={{&v},{0,&a[1][0]}};
 int f[][3]={[2]={7},[0]={1,2}}; int g[3][2]={[1][1]=5,6}; static int h[2][2]={{1,2},{[1]=9}}; _Bool q[2][2]={{5,0},{2}}; int k[2][2]={{fn(1),fn(2)},{fn(3)}}; int z[2][3]={}; int w[X][X]={{0}};
 union U un[2]={{.p={1,2}},{.d=1.5}}; struct{int m[2][2];struct P n[2];}st={{{1,2},{3,4}},{{5,6},{7}}}; long long ll[2][2]={{-1,1u<<31},{~0}}; wchar_t wc[2][3]={L"ab",L"c"};
 for(int i=0;i<2;i++)for(int j=0;j<2;j++)printf("%g %d %d %d %d %s %d %g %d%d %d %lld %d|",r[i][j],a[i][j],b[i][j],c[i][j][0],d[i][j],s[i][j]?s[i][j]:"-",t[i][j],e[i][j],q[i][j],h[i][j],k[i][j],ll[i][j],(int)wc[i][j]);
 puts(""); printf("%zu %zu %zu %zu %zu %s %.3s %d %d%d %d %d\n",sizeof r/16,sizeof b/8,sizeof u,sizeof f,sizeof wc,t[2],u[1],*p[1][1],p[0][0]==&v,p[0][1]==0,f[2][0],g[2][0]);
 printf("%d %d %d %g %d %d %d %d %d\n",d[1][2],g[1][1],un[0].p.y,un[1].d,st.m[1][0],st.n[1].x,z[1][2],w[1][1],a[1][0]);
 int (*cl)[2]=(int[][2]){{1,2},{3}}; printf("%d %d\n",cl[1][0],cl[0][1]);
 for(int n=0;n<2;n++){int loc[2][2]={{n}};loc[1][1]++;printf("%d%d ",loc[0][0],loc[1][1]);} puts(""); return 0; }
