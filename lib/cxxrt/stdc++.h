/* SPDX-License-Identifier: Zlib */
/* The libstdc++.so.6 names lib/cxxrt uses. Declared from the Itanium C++ ABI
   and the mangled names the library exports (nm -D), not copied from it.

   THE FILE NAME IS LOAD-BEARING: pxx binds a declaration to the shared
   library its header's name maps to (stdc++.h -> libstdc++.so.6, when that
   library defines the name), functions through the GOT and variables (the
   vtables and type_info objects below) by copy relocation. */
#ifndef PXX_CXXRT_STDCXX_H
#define PXX_CXXRT_STDCXX_H 1

#include <stddef.h>

/* std::exception and its library-defined subclasses: vtables (the object's
   vptr is vtable + 16, past offset-to-top and the type_info pointer),
   type_info objects, constructors from const char *, destructors. */
extern char _ZTISt9exception[];
extern char _ZTVSt9bad_alloc[], _ZTISt9bad_alloc[];
extern char _ZTVSt20bad_array_new_length[], _ZTISt20bad_array_new_length[];
extern char _ZTVSt8bad_cast[], _ZTISt8bad_cast[];
extern char _ZTVSt10bad_typeid[], _ZTISt10bad_typeid[];
extern char _ZTVSt17bad_function_call[], _ZTISt17bad_function_call[];
extern char _ZTVSt13bad_exception[], _ZTISt13bad_exception[];
extern char _ZTISt11logic_error[], _ZTISt12domain_error[], _ZTISt16invalid_argument[],
            _ZTISt12length_error[], _ZTISt12out_of_range[];
extern char _ZTISt13runtime_error[], _ZTISt11range_error[], _ZTISt14overflow_error[],
            _ZTISt15underflow_error[];

extern void _ZNSt9bad_allocD1Ev(void *);
extern void _ZNSt20bad_array_new_lengthD1Ev(void *);
extern void _ZNSt8bad_castD1Ev(void *);
extern void _ZNSt10bad_typeidD1Ev(void *);
extern void _ZNSt17bad_function_callD1Ev(void *);
extern void _ZNSt13bad_exceptionD1Ev(void *);

extern void _ZNSt11logic_errorC1EPKc(void *, const char *);
extern void _ZNSt12domain_errorC1EPKc(void *, const char *);
extern void _ZNSt16invalid_argumentC1EPKc(void *, const char *);
extern void _ZNSt12length_errorC1EPKc(void *, const char *);
extern void _ZNSt12out_of_rangeC1EPKc(void *, const char *);
extern void _ZNSt13runtime_errorC1EPKc(void *, const char *);
extern void _ZNSt11range_errorC1EPKc(void *, const char *);
extern void _ZNSt14overflow_errorC1EPKc(void *, const char *);
extern void _ZNSt15underflow_errorC1EPKc(void *, const char *);
extern void _ZNSt11logic_errorD1Ev(void *);
extern void _ZNSt12domain_errorD1Ev(void *);
extern void _ZNSt16invalid_argumentD1Ev(void *);
extern void _ZNSt12length_errorD1Ev(void *);
extern void _ZNSt12out_of_rangeD1Ev(void *);
extern void _ZNSt13runtime_errorD1Ev(void *);
extern void _ZNSt11range_errorD1Ev(void *);
extern void _ZNSt14overflow_errorD1Ev(void *);
extern void _ZNSt15underflow_errorD1Ev(void *);

/* The vtables a program's own type_info objects point at (vptr = vtable +
   16): a class with no base, one with a single public non-virtual base at
   offset 0. And the library's type_info for int and const char *. */
extern char _ZTVN10__cxxabiv117__class_type_infoE[];
extern char _ZTVN10__cxxabiv120__si_class_type_infoE[];
extern char _ZTIi[], _ZTIPKc[];

/* std::get_new_handler() */
typedef void (*pxx_cxx_new_handler)(void);
extern pxx_cxx_new_handler _ZSt15get_new_handlerv(void);
/* abi::__cxa_demangle */
extern char *__cxa_demangle(const char *mangled, char *buf, size_t *len, int *status);

#endif
