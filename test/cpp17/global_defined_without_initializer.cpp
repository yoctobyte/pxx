// A variable declared extern (a header's declaration) and then defined here
// without an initializer is this file's definition: gcc toplev.cc
// `FILE *asm_out_file;`. The definition kept the declaration's extern and
// nothing defined it; and one never used in its own file was not emitted at
// all (the cc1 link had asm_out_file, alias_pairs and more undefined).
#include <stdio.h>
extern int counter;
struct P { int a, b; };
extern P point;
extern int table[4];
int counter;
P point;
int table[4];
int never_used_here;
int main () { counter = 3; point.b = 4; table[2] = 5; printf ("%d %d %d\n", counter, point.a + point.b, table[2] + table[0]); return 0; }
