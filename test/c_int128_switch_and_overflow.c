typedef __int128 S; typedef unsigned __int128 U; int printf(const char*,...);
static void p(const char*n,U v){printf("%s %lx %lx\n",n,(long)(v>>64),(long)v);}
enum { K = 7 };
int f(S v){ switch(v){ case 0: return 10; case ((S)1<<70): return 11; case ((S)1<<70)+1: return 12; case -((S)1<<100): return 13; case -5 ... 3*-1: return 14; case ((S)1<<80) ... ((S)1<<80)+9: return 15; case K: case 'x': return 16; default: return 99; } }
int g(U v,int k){ int r=0; switch(v*2){ case 4: r+=1; case ~(U)1: r+=10; break; case 6: switch(k){case 1: r=100; break; default: switch((S)k){case 2: r=200; break; case 3: r=300;} r++; } break; } return r; }
int nd(U v){ switch(v){ case 1: return 1; } return 2; }
int main(void){ S t[]={0,(S)1<<70,((S)1<<70)+1,((S)1<<70)+2,-((S)1<<100),-5,-4,-3,-2,(S)1<<80,((S)1<<80)+9,((S)1<<80)+10,7,120,(S)1<<64};
 for(int i=0;i<15;i++) printf("%d ",f(t[i])); printf("\n");
 printf("%d %d %d %d %d %d %d\n",g(2,0),g(-1,0),g(3,1),g(3,2),g(3,3),g(3,4),nd(((U)1<<64)+1));
 S r; U u; long l; unsigned char uc; int i; int o;
#define T(n,op,a,b,d) o=__builtin_##op##_overflow(a,b,&d); printf("%d ",o); p(n,d);
 S big=(S)1<<126, mn=(S)((U)1<<127), one=1, m1=-1; U um=(U)-1;
 T("a1",add,big,big,r) T("a2",add,big,big,u) T("a3",add,um,1,u) T("a4",add,mn,m1,r) T("a5",add,mn,um,r) T("a6",add,um,m1,u)
 T("s1",sub,mn,one,r) T("s2",sub,one,(U)2,u) T("s3",sub,(S)5,(S)9,l) T("s4",sub,(S)5,(S)9,uc) T("s5",sub,0,mn,r) T("s6",sub,0,mn,u) T("s7",sub,m1,um,r)
 T("m1",mul,big,2,r) T("m2",mul,big,2,u) T("m3",mul,big,4,u) T("m4",mul,big,-2,r) T("m5",mul,mn,m1,r) T("m6",mul,um,um,u) T("m7",mul,m1,m1,uc) T("m8",mul,0,um,r) T("m9",mul,um,0L,u) T("ma",mul,(S)1<<62,2,l) T("mb",mul,(S)1<<62,-2,l)
 T("n1",add,2000000000,2000000000,i) T("n2",add,2000000000,2000000000,l) T("n3",mul,~0UL,~0UL,l) T("n4",mul,1L<<62,4,r) T("n5",sub,1u,2u,i) i=5; T("n6",add,i++,i,i)
 printf("%d %d %d %d\n",__builtin_add_overflow_p(big,big,(S)0),__builtin_add_overflow_p(big,big,(U)0),__builtin_mul_overflow_p(big,big,0),__builtin_add_overflow_p(1,2,(char)0)); return 0; }
