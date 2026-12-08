/* The one out-of-line libstdc++ function test/c_dynexport_interposes.c calls.
   The header is named after the library on purpose: pxx binds a prototype to
   the shared library its header's name maps to (stdc++.h -> libstdc++.so.6),
   when that library exports the symbol.
   std::__cxx11::basic_string<char>::at(unsigned long) */
struct pxx_cxx_string { char *p; unsigned long n; char buf[16]; };
extern char *_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE2atEm(struct pxx_cxx_string *,
                                                                         unsigned long);
