// Stringizing a macro parameter makes each run of white space one space,
// none at either end, but keeps string and character literals exact (C
// 6.10.3.2). gcc genmodes stringizes an ADJUST_FLOAT_FORMAT argument
// spread over tab-indented lines; its tabs reached insn-modes.cc.
#include <stdio.h>
#define S(x) #x
int main () {
  puts (S(a
			  ? b   :	c));
  puts (S(  "x  \"y\"  " +   '\''   z   '"'  ));
  return 0;
}
