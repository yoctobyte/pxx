/* Names from libstdc++.so.6 that test/c_dynexport_interposes.c and
   test/c_copyreloc_import.c use. The header is named after the library on
   purpose: pxx binds a declaration to the shared library its header's name
   maps to (stdc++.h -> libstdc++.so.6), when that library defines it. */
struct pxx_cxx_string { char *p; unsigned long n; char buf[16]; };
/* std::__cxx11::basic_string<char>::at(unsigned long) */
extern char *_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE2atEm(struct pxx_cxx_string *,
                                                                         unsigned long);
/* std::out_of_range::out_of_range(const char *), ~out_of_range() */
extern void _ZNSt12out_of_rangeC1EPKc(void *self, const char *msg);
extern void _ZNSt12out_of_rangeD1Ev(void *self);
/* typeinfo for std::exception, std::logic_error, std::runtime_error,
   std::out_of_range: VARIABLES of the library, imported by copy relocation */
extern char _ZTISt9exception[], _ZTISt11logic_error[], _ZTISt13runtime_error[],
            _ZTISt12out_of_range[];
