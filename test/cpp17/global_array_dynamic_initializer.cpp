// A global array whose initializer runs code is built in the init function.
// C has no array assignment, and `vals = (int [3]){seven (), 2, 8};` left
// the array garbage; it is now built in a local and copied.
#include <stdio.h>
static int seven () { return 7; }
struct entry { int (*fn) (); int v; };
static int vals[3] = { seven (), 2, seven () + 1 };
static entry ents[2] = { { seven, seven () }, { 0, 4 } };
int main () { printf ("%d %d %d %d %d\n", vals[0], vals[1], vals[2], ents[0].v, ents[1].v); return 0; }
