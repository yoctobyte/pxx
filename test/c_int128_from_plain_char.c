typedef __int128 S; int printf(const char*,...);
static void p(const char*n,S v){printf("%s %ld %ld\n",n,(long)(v>>64),(long)v);}
typedef struct { char c; char a[3]; signed char s; } R; char gc=-5; 
char f(void){return -5;} S g(char c){return c;} S h(S x){return x;}
int main(void){ volatile char y=-5; char z=-5; R r={-5,{-5,-5,-5},-5}; char*q=&z; S v;
 v=y; p("vol",v); v=z; p("loc",v); v=gc; p("glob",v); v=r.c; p("fld",v); v=r.a[1]; p("arr",v); v=*q; p("ptr",v); v=f(); p("call",v); p("ret",g(z)); p("arg",h(z)); p("cast",(S)z); p("castv",(S)y); p("add",(S)1+z); p("adda",(S)1+r.a[1]); v=1; v+=z; p("cmp",v); v=(unsigned char)z; p("uc",v); v=r.s; p("sc",v); p("inc",(S)z++); v=(char)300; p("c300",v); v=z?z:y; p("tern",v); v=(z=-7); p("asg",v); S w={z}; p("ini",w); v=(int)z; p("int",v); return 0; }
