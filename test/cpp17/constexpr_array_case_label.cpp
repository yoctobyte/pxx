// An element of a constexpr array is a constant expression: as a case
// label it is folded (gcc attribs.cc `case mode_chars[access_none]:`, a
// static constexpr member array; the C case label got the array access
// and the C parser stopped with "expected ':'").
#include <stdio.h>
#include "constexpr_array_case_label.h"
acc::mode acc::from (char c) { switch (c) { case chars[none]: return none; case chars[rd]: return rd; case chars[wr]: return wr; } return none; }
constexpr char ns_chars[2] = { 1, 2 };
constexpr int primes[] = { 2, 3, 5, 7 };
constexpr char word[] = "abc";
int g (int c) { switch (c) { case ns_chars[1]: return 9; case primes[3]: return 8; case word[2]: return 6; } return 0; }
int main () { printf ("%d %d %d %d %d %d\n", (int) acc::from (114), (int) acc::from (119), (int) acc::from (45), g (2), g (7), g (99)); }
