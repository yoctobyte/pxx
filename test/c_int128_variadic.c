#include <stdarg.h>
#include <stdio.h>
typedef __int128 S; typedef unsigned __int128 U;
static void p(U v){printf("%lx:%lx ",(long)(v>>64),(long)v);}
__attribute__((noinline)) void v(const char*f,...){ va_list a,b; va_start(a,f); va_copy(b,a);
 for(int k=0;k<2;k++) for(const char*c=f;*c;c++) switch(*c){case 'i':printf("%d ",k?va_arg(b,int):va_arg(a,int));break;case 'd':printf("%g ",k?va_arg(b,double):va_arg(a,double));break;case 'q':p(k?va_arg(b,S):va_arg(a,S));break;case 'l':printf("%Lg ",k?va_arg(b,long double):va_arg(a,long double));} puts(""); va_end(a); va_end(b);}
__attribute__((noinline)) void w(int n,S x,int m,...){va_list a;va_start(a,m);p(x);p(va_arg(a,U));printf("%d ",va_arg(a,int));p(va_arg(a,S));puts("");va_end(a);}
int main(void){ S q=((S)3<<70)+5; v("q",q); v("iq",1,q); v("iiq",1,2,q); v("iiiiiq",1,2,3,4,5,q); v("iiiiiiqi",1,2,3,4,5,6,q,9); v("iiiiiqqiq",1,2,3,4,5,q,-q,7,q+1); v("dqidql",1.5,q,3,2.5,-q,3.5L); v("qqqqqiq",q,q+1,q+2,q+3,q+4,8,q+5); w(1,q,2,(U)q+1,5,-q); return 0; }
