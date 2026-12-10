// A class or enum name declared in the scope of a variable of the same
// name is hidden by it ([basic.scope.hiding]/2): `const char *clause;
// enum clause { .. } ccode; strcmp (clause, ..)` names the variable (gcc
// c-parser.cc). The tag is still reachable as `enum clause` / `struct stat`.
#include <stdio.h>
#include <string.h>
int main () { const char *clause = "match"; enum clause { match, adjust } ccode = adjust; if (strcmp (clause, "match") == 0) ccode = match; struct stat { int x; }; int stat = 3; printf ("%d %d %d\n", (int) ccode, stat, (int) sizeof (struct stat)); }
