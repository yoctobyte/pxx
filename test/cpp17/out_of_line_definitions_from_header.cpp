// Functions, members and a variable declared in a header and defined in the
// main file are the main file's: analysed and exported even when nothing in
// the file uses them (gcc rtl-ssa/insns.cc exported none of its members,
// and an out-of-line member near its class was emitted static). The
// export is checked with nm; here the definitions must also run.
#include <stdio.h>
#include "out_of_line_definitions_from_header.h"
int ool::cost () const { return k * 3; }
int ool::twice (int x) { return 2 * x; }
int ool_free (int x) { return x + 1; }
int ool_count = 7;
int main () { ool o{4}; printf ("%d %d %d %d\n", o.cost (), ool::twice (5), ool_free (1), ool_count); }
