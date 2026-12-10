// equal to g++: a redeclaration adds a default argument the friend declaration
// lacked (gcc pretty-print.h's pp_output_formatted_text)
#include <stdio.h>
struct U;
class P { int v = 5; friend void out (P *, const U *); };
extern void out (P *, const U * = nullptr);
void out (P *p, const U *u) { printf ("%d %d\n", p->v, u == nullptr); }
int main () { P p; out (&p); return 0; }
