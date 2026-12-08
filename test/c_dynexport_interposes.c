/* A definition in the program that a DT_NEEDED library names is exported in
   the executable's .dynsym, so the library binds to the program's copy (GNU
   ld's rule). Here: std::string::at() inside libstdc++.so.6 reports an index
   past the end through std::__throw_out_of_range_fmt, which this program
   defines -- the C++ runtime's overrides of std::__throw_* work this way.
   Nothing in the program calls the override, so it must also survive
   dead-code elimination. Before the fix: libstdc++ used its own copy, threw
   std::out_of_range, and the program died in std::terminate.
   bug-c-a-dynamic-executable-does-not-export-what-its-shared-libraries-reference */
#include <stdio.h>
#include <stdlib.h>
#include "c_dynexport/stdc++.h"

/* std::__throw_out_of_range_fmt(const char *, ...) */
void _ZSt24__throw_out_of_range_fmtPKcz(const char *fmt, ...)
{
  printf("interposed: %.20s\n", fmt);
  exit(0);
}

int main(void)
{
  struct pxx_cxx_string s;
  s.p = s.buf; s.n = 0; s.buf[0] = 0;
  _ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE2atEm(&s, 5);
  puts("not interposed");
  return 1;
}
