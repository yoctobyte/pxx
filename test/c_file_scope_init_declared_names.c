/* File-scope initialisers whose names are all declared, in the shapes the
   undeclared-name check looks at. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
struct s { int a, b; }; enum { E1, E2 };
struct s v = { .a = E1, b: E2 }, *pv = &v;
size_t o = offsetof(struct s, b), o2[2] = { offsetof(struct s, b), sizeof(struct { int q, r; }) };
int first = 1, *pf = &first, (*cmp)(const char *, const char *) = strcmp, last;
struct n { struct n *nx; int v; } self = { &self, E2 };
long al[2] = { (long)&first, E2 };
int (*tab[])(const char *) = { puts, (int (*)(const char *))puts, NULL };
struct s *cl = &(struct s){ E2, E1 };
#define SI(x) ({ int t = x; t; })
int main(void) { static long g = (long)&first; printf("%d %d %d %d %d\n", (int)o, (int)o2[1], *pf, self.v, cl->a); return !(g == al[0]); }
