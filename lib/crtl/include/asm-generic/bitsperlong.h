/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <asm-generic/bitsperlong.h> -- __BITS_PER_LONG, the width of `long',
 * when the architecture's <asm/bitsperlong.h> has not set it.
 *
 * Found building Linux's host tools on site with the ladder's gcc, whose
 * only system headers are crtl's. feature-nodisx-linux-recipe
 */
#ifndef _CRTL_ASM_GENERIC_BITSPERLONG_H
#define _CRTL_ASM_GENERIC_BITSPERLONG_H

#ifndef __BITS_PER_LONG
#define __BITS_PER_LONG (__SIZEOF_LONG__ * 8)
#endif
#ifndef __BITS_PER_LONG_LONG
#define __BITS_PER_LONG_LONG 64
#endif

#endif
