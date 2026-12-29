/* SPDX-License-Identifier: Zlib */
/* C runtime: <stdbit.h> (C23): counting and finding bits, for each unsigned
   type, and the type-generic macros over them. */
#ifndef _CRTL_STDBIT_H
#define _CRTL_STDBIT_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#define __STDC_VERSION_STDBIT_H__ 202311L
#define __STDC_ENDIAN_LITTLE__ 1234
#define __STDC_ENDIAN_BIG__    4321
#define __STDC_ENDIAN_NATIVE__ __BYTE_ORDER__

/* all of them in 64 bits; w is the width of the argument's type */
static inline unsigned __crtl_bw(unsigned long long x) { return x ? 64 - (unsigned)__builtin_clzll(x) : 0; }
static inline unsigned __crtl_tz(unsigned long long x, unsigned w) { return x ? (unsigned)__builtin_ctzll(x) : w; }

#define __CRTL_STDBIT(T, s) \
static inline unsigned stdc_leading_zeros_##s(T x) { return 8 * sizeof(T) - __crtl_bw(x); } \
static inline unsigned stdc_leading_ones_##s(T x) { return 8 * sizeof(T) - __crtl_bw((T)~x); } \
static inline unsigned stdc_trailing_zeros_##s(T x) { return __crtl_tz(x, 8 * sizeof(T)); } \
static inline unsigned stdc_trailing_ones_##s(T x) { return __crtl_tz((T)~x, 8 * sizeof(T)); } \
static inline unsigned stdc_first_leading_zero_##s(T x) { return (T)~x ? 8 * sizeof(T) + 1 - __crtl_bw((T)~x) : 0; } \
static inline unsigned stdc_first_leading_one_##s(T x) { return x ? 8 * sizeof(T) + 1 - __crtl_bw(x) : 0; } \
static inline unsigned stdc_first_trailing_zero_##s(T x) { return (T)~x ? __crtl_tz((T)~x, 0) + 1 : 0; } \
static inline unsigned stdc_first_trailing_one_##s(T x) { return x ? __crtl_tz(x, 0) + 1 : 0; } \
static inline unsigned stdc_count_ones_##s(T x) { return (unsigned)__builtin_popcountll(x); } \
static inline unsigned stdc_count_zeros_##s(T x) { return 8 * sizeof(T) - (unsigned)__builtin_popcountll(x); } \
static inline bool stdc_has_single_bit_##s(T x) { return x && !(x & (T)(x - 1)); } \
static inline unsigned stdc_bit_width_##s(T x) { return __crtl_bw(x); } \
static inline T stdc_bit_floor_##s(T x) { return x ? (T)(1ull << (__crtl_bw(x) - 1)) : 0; } \
static inline T stdc_bit_ceil_##s(T x) { return x <= 1 ? 1 : (T)(2ull << (__crtl_bw(x - 1) - 1)); }

__CRTL_STDBIT(unsigned char, uc)
__CRTL_STDBIT(unsigned short, us)
__CRTL_STDBIT(unsigned int, ui)
__CRTL_STDBIT(unsigned long, ul)
__CRTL_STDBIT(unsigned long long, ull)
#undef __CRTL_STDBIT

#define __CRTL_STDBIT_G(f, x) _Generic((x), unsigned char: f##_uc, unsigned short: f##_us, \
  unsigned int: f##_ui, unsigned long: f##_ul, unsigned long long: f##_ull)(x)
#define stdc_leading_zeros(x) __CRTL_STDBIT_G(stdc_leading_zeros, x)
#define stdc_leading_ones(x) __CRTL_STDBIT_G(stdc_leading_ones, x)
#define stdc_trailing_zeros(x) __CRTL_STDBIT_G(stdc_trailing_zeros, x)
#define stdc_trailing_ones(x) __CRTL_STDBIT_G(stdc_trailing_ones, x)
#define stdc_first_leading_zero(x) __CRTL_STDBIT_G(stdc_first_leading_zero, x)
#define stdc_first_leading_one(x) __CRTL_STDBIT_G(stdc_first_leading_one, x)
#define stdc_first_trailing_zero(x) __CRTL_STDBIT_G(stdc_first_trailing_zero, x)
#define stdc_first_trailing_one(x) __CRTL_STDBIT_G(stdc_first_trailing_one, x)
#define stdc_count_zeros(x) __CRTL_STDBIT_G(stdc_count_zeros, x)
#define stdc_count_ones(x) __CRTL_STDBIT_G(stdc_count_ones, x)
#define stdc_has_single_bit(x) __CRTL_STDBIT_G(stdc_has_single_bit, x)
#define stdc_bit_width(x) __CRTL_STDBIT_G(stdc_bit_width, x)
#define stdc_bit_floor(x) __CRTL_STDBIT_G(stdc_bit_floor, x)
#define stdc_bit_ceil(x) __CRTL_STDBIT_G(stdc_bit_ceil, x)
#endif
