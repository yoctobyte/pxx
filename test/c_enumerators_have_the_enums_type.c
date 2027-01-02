#include <stdio.h>
#define G(x) _Generic((x), int:"int", unsigned:"uint", long:"long", unsigned long:"ulong", long long:"llong", unsigned long long:"ullong", default:"?")
enum a { A1 = 1, A2 = 0x80000000, A3 = 3 }; enum b { B1 = -1, B2 = 0x80000000 }; enum c { C1, C2 = 0x100000000 }; enum d { D1 = -5, D2 = 0x7fffffff }; enum e { E1 = 1, E2 = 0xffffffffffffffff };
typedef enum { F1, F2 = 4294967295u } F; enum g { G0 = 0x7fffffff, G1 }; enum h { H1 = sizeof(int), H2 = 2L, H3 = 5u }; struct s { enum { S1 = 2, S2 = 0xf0000000 } k; };
int f(void) { enum { L1 = 7, L2 = 0x90000000 }; return -1 < L1; }
int main(void) {
#define P(x) printf("%s %d %s %d %lld\n", #x, (int)sizeof(x), G(x), -1 < x, (long long)x)
  P(A1); P(A2); P(A3); P(B1); P(B2); P(C1); P(C2); P(D1); P(D2); P(E1); P(E2); P(F1); P(F2); P(G0); P(G1); P(H1); P(H2); P(H3); P(S1); P(S2);
  enum a x = A1; enum b y = B1; F z = F1; enum h w = H1; P(x); P(y); P(z); P(w); printf("%d %d %lld %d\n", f(), (int)sizeof(enum c), (long long)(A1 - 2), (int)(A1 - 2 > 0)); return 0; }
