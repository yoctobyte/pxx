// `struct X;`, `typedef struct X X;`, then `struct X { ... }`: the definition
// found the typedef and made a second class, so X (through the typedef)
// stayed incomplete (gcc cpplib.h cpp_hashnode: "has no member ident").
#include <stdio.h>
struct hn;
struct lm { hn *p; };
typedef struct hn hn;
struct idt { int len; };
struct hn { struct idt ident; int x; };
struct mac { union { hn **params; } parm; };
#define NODE_LEN(N) ((&(N)->ident)->len)
int main () { hn a; a.ident.len = 7; hn *pa = &a; mac m; m.parm.params = &pa; lm l { &a }; printf ("%d %d\n", NODE_LEN (m.parm.params[0]), l.p->ident.len); }
