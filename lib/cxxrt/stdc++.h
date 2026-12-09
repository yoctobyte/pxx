/* SPDX-License-Identifier: Zlib */
/* The libstdc++.so.6 names lib/cxxrt uses. Declared from the Itanium C++ ABI
   and the mangled names the library exports (nm -D), not copied from it.

   THE FILE NAME IS LOAD-BEARING: pxx binds a declaration to the shared
   library its header's name maps to (stdc++.h -> libstdc++.so.6, when that
   library defines the name), functions through the GOT and variables (the
   vtables and type_info objects below) by copy relocation. */
#ifndef PXX_CXXRT_STDCXX_H
#define PXX_CXXRT_STDCXX_H 1

#ifndef PXX_CXXRT_FREESTANDING
#include <stddef.h>
#endif

/* std::exception and its library-defined subclasses: vtables (the object's
   vptr is vtable + 16, past offset-to-top and the type_info pointer),
   type_info objects, constructors from const char *, destructors. */
extern char _ZTISt9exception[];
extern char _ZTISt9bad_alloc[];
extern void *_ZTVSt9bad_alloc[];
extern char _ZTISt20bad_array_new_length[];
extern void *_ZTVSt20bad_array_new_length[];
extern char _ZTISt8bad_cast[];
extern void *_ZTVSt8bad_cast[];
extern char _ZTISt10bad_typeid[];
extern void *_ZTVSt10bad_typeid[];
extern char _ZTISt17bad_function_call[];
extern void *_ZTVSt17bad_function_call[];
extern char _ZTISt13bad_exception[];
extern void *_ZTVSt13bad_exception[];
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
extern void *_ZTVN10__cxxabiv117__class_type_infoE[];
extern void *_ZTVN10__cxxabiv120__si_class_type_infoE[];
/* ...and the rest of the Itanium type_info classes, for the objects the
   C++17 frontend emits: several or virtual bases, enums, arrays, functions,
   pointers (to a class: the library defines _ZTI only for fundamentals and
   pointers to them) and pointers to members. */
extern void *_ZTVN10__cxxabiv121__vmi_class_type_infoE[];
extern void *_ZTVN10__cxxabiv116__enum_type_infoE[];
extern void *_ZTVN10__cxxabiv117__array_type_infoE[];
extern void *_ZTVN10__cxxabiv120__function_type_infoE[];
extern void *_ZTVN10__cxxabiv119__pointer_type_infoE[];
extern void *_ZTVN10__cxxabiv129__pointer_to_member_type_infoE[];
extern char _ZTIi[], _ZTIPKc[];

/* std::error_code is { int value; const std::error_category *cat; }, 16
   bytes. ios_base::failure, system_error and future_error are 32 bytes: a
   runtime_error/logic_error (vptr + message) and then that error_code.
   regex_error is 24: a runtime_error and its regex_constants::error_type. */
struct pxx_cxx_error_code { int value; const void *cat; };
extern const void *_ZSt15future_categoryv(void);
/* std::_V2::generic_category(): the C++11-ABI category; the plain
   _ZSt16generic_categoryv is the old COW-string one, whose message() a
   C++11 ios_base::failure reads as an empty string */
extern const void *_ZNSt3_V216generic_categoryEv(void);
extern const void *_ZSt17iostream_categoryv(void);
extern char _ZTINSt8ios_base7failureB5cxx11E[], _ZTISt12system_error[], _ZTISt12future_error[],
            _ZTISt11regex_error[];
extern void *_ZTVSt12system_error[], *_ZTVSt12future_error[];
/* std::ios_base::failure::failure(const char *, const std::error_code &) */
extern void _ZNSt8ios_base7failureB5cxx11C1EPKcRKSt10error_code(void *, const char *,
                                                                const struct pxx_cxx_error_code *);
extern void _ZNSt8ios_base7failureB5cxx11D1Ev(void *);
extern void _ZNSt12system_errorD1Ev(void *);
extern void _ZNSt12future_errorD1Ev(void *);
/* std::regex_error::regex_error(std::regex_constants::error_type) */
extern void _ZNSt11regex_errorC1ENSt15regex_constants10error_typeE(void *, int);
extern void _ZNSt11regex_errorD1Ev(void *);

/* std::get_new_handler() */
typedef void (*pxx_cxx_new_handler)(void);
extern pxx_cxx_new_handler _ZSt15get_new_handlerv(void);
/* abi::__cxa_demangle */
extern char *__cxa_demangle(const char *mangled, char *buf, size_t *len, int *status);

#endif
