// The alternative tokens of standard C++ (gcc analyzer/kf-lang-cp.cc:
// cd.num_args () == 1 or cd.num_args () == 2).
#include <stdio.h>
int main(int argc, char **) { int a = 6, b = 3; bool t = (argc == 1 or argc == 2) and not (a == b); a and_eq 3; b or_eq 4; int c = a bitand 7, d = a bitor 8, e = a xor 1, f = compl 0; printf("%d %d %d %d %d %d %d %d\n", (int)t, a, b, c, d, e, f, (int)(a not_eq b)); }
