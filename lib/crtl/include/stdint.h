/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_STDINT_H
#define PXX_CRTL_STDINT_H 1

typedef signed char int8_t;
typedef unsigned char uint8_t;
typedef short int16_t;
typedef unsigned short uint16_t;
typedef int int32_t;
typedef unsigned int uint32_t;

/* the 64-bit types as glibc has them ([7.20.1.1]; bits/types.h): long on
   LP64 targets (x86-64, aarch64 Linux), long long on 32-bit and LLP64
   ones. Same size either way, but a different type: a program's own
   `typedef unsigned long uint64_t` (GRUB's posix_wrap) must agree, and
   C++ mangles int64_t as `l` as g++ does. inttypes.h follows (PRId64). */
#ifdef __LP64__
#define __PXX_I64 long
#define __PXX_U64 unsigned long
#define __PXX_I64C(c) c ## L
#define __PXX_U64C(c) c ## UL
#else
#define __PXX_I64 long long
#define __PXX_U64 unsigned long long
#define __PXX_I64C(c) c ## LL
#define __PXX_U64C(c) c ## ULL
#endif
typedef __PXX_I64 int64_t;
typedef __PXX_U64 uint64_t;

typedef long intptr_t;
typedef unsigned long uintptr_t;

typedef __PXX_I64 intmax_t;
typedef __PXX_U64 uintmax_t;

typedef signed char int_least8_t;
typedef unsigned char uint_least8_t;
typedef short int_least16_t;
typedef unsigned short uint_least16_t;
typedef int int_least32_t;
typedef unsigned int uint_least32_t;
typedef __PXX_I64 int_least64_t;
typedef __PXX_U64 uint_least64_t;

typedef signed char int_fast8_t;
typedef unsigned char uint_fast8_t;
typedef long int_fast16_t;
typedef unsigned long uint_fast16_t;
typedef long int_fast32_t;
typedef unsigned long uint_fast32_t;
typedef __PXX_I64 int_fast64_t;
typedef __PXX_U64 uint_fast64_t;

#define INT8_MIN (-128)
#define INT8_MAX 127
/* int constants, as in glibc: uint8_t and uint16_t promote to int (limits.h
   UCHAR_MAX has the same note) */
#define UINT8_MAX 255
#define INT16_MIN (-32768)
#define INT16_MAX 32767
#define UINT16_MAX 65535
#define INT32_MIN (-2147483647 - 1)
#define INT32_MAX 2147483647
#define UINT32_MAX 4294967295U
#define INT64_MIN (-__PXX_I64C(9223372036854775807) - 1)
#define INT64_MAX __PXX_I64C(9223372036854775807)
#define UINT64_MAX __PXX_U64C(18446744073709551615)

#define INTMAX_MIN INT64_MIN
#define INTMAX_MAX INT64_MAX
#define UINTMAX_MAX UINT64_MAX

/* size_t / ptrdiff_t / intptr_t limits — pointer-width (long = native model;
   the compiler predefines __LP64__ / __ILP32__ per target). */
#ifdef __LP64__
#define SIZE_MAX     UINT64_MAX
#define PTRDIFF_MIN  INT64_MIN
#define PTRDIFF_MAX  INT64_MAX
#define INTPTR_MIN   INT64_MIN
#define INTPTR_MAX   INT64_MAX
#define UINTPTR_MAX  UINT64_MAX
#else
#define SIZE_MAX     UINT32_MAX
#define PTRDIFF_MIN  INT32_MIN
#define PTRDIFF_MAX  INT32_MAX
#define INTPTR_MIN   INT32_MIN
#define INTPTR_MAX   INT32_MAX
#define UINTPTR_MAX  UINT32_MAX
#endif

/* C99 7.18.4 integer constant macros: expand an integer constant to one of the
   corresponding type. The narrow ones are no-ops (the value already has at least
   int rank); the 64-bit / max ones append the width+signedness suffix via `##`. */
#define INT8_C(c)    c
#define INT16_C(c)   c
#define INT32_C(c)   c
#define INT64_C(c)   __PXX_I64C(c)
#define UINT8_C(c)   c
#define UINT16_C(c)  c
#define UINT32_C(c)  c ## U
#define UINT64_C(c)  __PXX_U64C(c)
#define INTMAX_C(c)  __PXX_I64C(c)
#define UINTMAX_C(c) __PXX_U64C(c)

#endif
