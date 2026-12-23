#include <stdio.h>
struct f{int n;char d[];}; struct f g={3,"abc"}; static struct f g2={3,{"abcd"}}; struct f g3={2,{'x','y',0}}; struct f g4={.d="zz",.n=1};
struct w{int n; int d[];} w1={1,{5,6,7}}; struct f *p=&(struct f){1,"q"};
struct u{char n; unsigned short d[];} u1={1,{1,2,3}}; int after=77;
int main(void){ static struct f s={3,"static"}; printf("%s %s %s %s %d %s %s %d %d\n",g.d,g2.d,g3.d,g4.d,w1.d[2],s.d,p->d,u1.d[2],after); return 0; }
