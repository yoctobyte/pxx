/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <asm/bitsperlong.h> -- __BITS_PER_LONG for the target, as the
 * kernel's UAPI has it (it is what the compiler says `long' is).
 *
 * Found building Linux's host tools on site with the ladder's gcc, whose
 * only system headers are crtl's. feature-nodisx-linux-recipe
 */
#ifndef _CRTL_ASM_BITSPERLONG_H
#define _CRTL_ASM_BITSPERLONG_H

#define __BITS_PER_LONG (__SIZEOF_LONG__ * 8)
#include <asm-generic/bitsperlong.h>

#endif
