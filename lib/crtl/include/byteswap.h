/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <byteswap.h> -- the GNU byte-order primitives.
 *
 * Macros, not functions, so they constant-fold and so no call crosses a
 * translation unit for three instructions' worth of work. The operand is
 * parenthesised and used once per subexpression, which is why `bswap_16(*p++)`
 * would be wrong here -- but that is glibc's contract too, and every caller in
 * the corpus passes a plain value.
 */
#ifndef _CRTL_BYTESWAP_H
#define _CRTL_BYTESWAP_H

#include <stdint.h>

#include <pxx/bswap.h>

#define bswap_16(x) __bswap_16(x)
#define bswap_32(x) __bswap_32(x)
#define bswap_64(x) __bswap_64(x)

#endif
