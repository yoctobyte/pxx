/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <asm/byteorder.h> -- the target's byte order, as the
 * compiler reports it, and its conversions.
 *
 * Found building Linux's host tools on site with the ladder's gcc, whose
 * only system headers are crtl's. feature-nodisx-linux-recipe
 */
#ifndef _CRTL_ASM_BYTEORDER_H
#define _CRTL_ASM_BYTEORDER_H

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#include <linux/byteorder/big_endian.h>
#else
#include <linux/byteorder/little_endian.h>
#endif

#endif
