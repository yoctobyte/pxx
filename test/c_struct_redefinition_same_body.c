/* A same-scope struct redefinition with the SAME body is accepted (the driver
   re-reads the stream; C23 allows it), and an inner scope makes a new tag. The
   different-body case is c_struct_redefinition_refused.c. */
#include <stdio.h>
struct s { int a; char b; };
struct s { int a; char b; };            /* C23: same content is fine */
struct n { struct in { int q; } i; int r; };
int f(void) { struct s { double d; } z; z.d = 2.5; return (int)z.d; }   /* inner scope: new tag */
typedef struct { int u; } T1;
typedef struct { long u; } T2;
union u { int i; float f; };
int main(void) { struct s v = {1, 2}; struct n w; w.i.q = 3; w.r = 4; T1 t1 = {5}; T2 t2 = {6}; union u uu; uu.i = 7;
  printf("%d %d %d %d %d %d %d %d\n", v.a, v.b, w.i.q, w.r, f(), t1.u, (int)t2.u, uu.i); return 0; }
