/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: the byte swaps under their RESERVED names, as glibc's
 * <bits/byteswap.h> has them. <endian.h> needs them for htobe32 and friends,
 * and must not hand the program the unreserved bswap_32: a program that never
 * includes <byteswap.h> may define its own (librhash's byte_order.h does,
 * reached through <stdlib.h> -> <sys/types.h> -> <endian.h>).
 * <byteswap.h> publishes the plain names on top of these.
 */
#ifndef _CRTL_PXX_BSWAP_H
#define _CRTL_PXX_BSWAP_H

#include <stdint.h>

#define __bswap_16(x) ((uint16_t)((((uint16_t)(x) & 0x00ffU) << 8) | \
                                (((uint16_t)(x) & 0xff00U) >> 8)))

#define __bswap_32(x) ((uint32_t)((((uint32_t)(x) & 0x000000ffUL) << 24) | \
                                (((uint32_t)(x) & 0x0000ff00UL) <<  8) | \
                                (((uint32_t)(x) & 0x00ff0000UL) >>  8) | \
                                (((uint32_t)(x) & 0xff000000UL) >> 24)))

#define __bswap_64(x) ((uint64_t)((((uint64_t)(x) & 0x00000000000000ffULL) << 56) | \
                                (((uint64_t)(x) & 0x000000000000ff00ULL) << 40) | \
                                (((uint64_t)(x) & 0x0000000000ff0000ULL) << 24) | \
                                (((uint64_t)(x) & 0x00000000ff000000ULL) <<  8) | \
                                (((uint64_t)(x) & 0x000000ff00000000ULL) >>  8) | \
                                (((uint64_t)(x) & 0x0000ff0000000000ULL) >> 24) | \
                                (((uint64_t)(x) & 0x00ff000000000000ULL) >> 40) | \
                                (((uint64_t)(x) & 0xff00000000000000ULL) >> 56)))

#endif
