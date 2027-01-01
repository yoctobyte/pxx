#include <stdio.h>
typedef int A[3]; typedef int U3; typedef struct { int a, b; } S; typedef int (*Fn)(int);
static int one(int x) { return x + 1; }
int f(void) { typedef int A[5]; typedef char S; typedef long Fn; typedef short Only; A a; S s = 1; Fn n = 2; Only o = 3; return sizeof a + sizeof s + sizeof n + sizeof o + sizeof(A); }
int g(void) { int Only = 4; return Only * 2; }
typedef double Only;
int h(void) { A a = { 1, 2, 3 }; S s = { 1, 2 }; Fn p = one; Only d = 1.5; if (a[0]) { typedef U3 U3b; typedef char U3; U3 c = 1; U3b b = 1; { typedef U3 U3[7]; U3 q; c += sizeof q; } return sizeof c + sizeof b + sizeof(U3) + c + p(1) + s.b + (int)(d * 2) + sizeof a; } return 0; }
int vl(int n) { typedef int V[n]; n = 9; V v; int r = sizeof v; for (int i = 0; i < 2; i++) { typedef int V[2]; r += sizeof(V); } return r + sizeof(V); }
int st(void) { return ({ typedef char A; (int)sizeof(A); }) + sizeof(A); }
/* only the length differs: this one was silent */
typedef int Q[3]; int qq(void) { typedef int Q[5]; Q a; return sizeof a; } 
int main(void) { printf("%d %zu ", qq(), sizeof(Q)); printf("%d %d %d %d %d %zu %zu %zu %zu\n", f(), g(), h(), vl(4), st(), sizeof(A), sizeof(S), sizeof(Only), sizeof(U3)); return 0; }
