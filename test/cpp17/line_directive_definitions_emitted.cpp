// Definitions after a `#line N "other-file"` are still this file's: gcc's
// generated insn-*.cc are mostly `#line N "i386.md"` sections, and the
// frontend took them for header content, so insn-attrtab.o held none of
// its 65 functions. A non-inline function or variable with external
// linkage has one definition, so it is emitted wherever its tokens say
// they come from; here main itself sits in such a section.
#include <stdio.h>
int before (int x) { return x + 1; }
#line 100 "rules.md"
int after (int x) { return x * 2; }
static int helper (int x) { return x - 1; }
inline int twice (int x) { return 2 * x; }
int table_size = 7;
struct S { static int count; int get () const { return count; } };
int S::count = 4;
int main () { S s; printf ("%d %d %d %d %d %d\n", before (1), after (3), helper (5), twice (2), table_size, s.get ()); return 0; }
