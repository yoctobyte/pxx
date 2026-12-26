/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <linux/swab.h> -- byte swapping: __swab16/32/64, the
 * half-word swaps, and the p (through a pointer) and s (in place) forms.
 *
 * Found building Linux's host tools on site with the ladder's gcc, whose
 * only system headers are crtl's. feature-nodisx-linux-recipe
 */
#ifndef _CRTL_LINUX_SWAB_H
#define _CRTL_LINUX_SWAB_H

#include <linux/types.h>

#define __swab16(x) ((__u16)__builtin_bswap16((__u16)(x)))
#define __swab32(x) ((__u32)__builtin_bswap32((__u32)(x)))
#define __swab64(x) ((__u64)__builtin_bswap64((__u64)(x)))
#define __constant_swab16(x) ((__u16)((((__u16)(x) & 0x00ffU) << 8) | (((__u16)(x) & 0xff00U) >> 8)))
#define __constant_swab32(x) ((__u32)((((__u32)(x) & 0x000000ffUL) << 24) | (((__u32)(x) & 0x0000ff00UL) << 8) | \
    (((__u32)(x) & 0x00ff0000UL) >> 8) | (((__u32)(x) & 0xff000000UL) >> 24)))
#define __constant_swab64(x) ((__u64)__constant_swab32((__u32)(x)) << 32 | __constant_swab32((__u32)((__u64)(x) >> 32)))
/* half-word swap, and bytes swapped within each half-word */
#define __swahw32(x) ((__u32)((((__u32)(x) & 0x0000ffffUL) << 16) | (((__u32)(x) & 0xffff0000UL) >> 16)))
#define __swahb32(x) ((__u32)((((__u32)(x) & 0x00ff00ffUL) << 8) | (((__u32)(x) & 0xff00ff00UL) >> 8)))
#define __constant_swahw32(x) __swahw32(x)
#define __constant_swahb32(x) __swahb32(x)
static __inline__ __u16 __swab16p(const __u16 *p) { return __swab16(*p); }
static __inline__ void __swab16s(__u16 *p) { *p = __swab16(*p); }
static __inline__ __u32 __swab32p(const __u32 *p) { return __swab32(*p); }
static __inline__ void __swab32s(__u32 *p) { *p = __swab32(*p); }
static __inline__ __u64 __swab64p(const __u64 *p) { return __swab64(*p); }
static __inline__ void __swab64s(__u64 *p) { *p = __swab64(*p); }
static __inline__ __u32 __swahw32p(const __u32 *p) { return __swahw32(*p); }
static __inline__ void __swahw32s(__u32 *p) { *p = __swahw32(*p); }
static __inline__ __u32 __swahb32p(const __u32 *p) { return __swahb32(*p); }
static __inline__ void __swahb32s(__u32 *p) { *p = __swahb32(*p); }

#endif
