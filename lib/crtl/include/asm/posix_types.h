/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <asm/posix_types.h> -- the __kernel_* types, per architecture
 * in the kernel's tree; crtl keeps them all in <linux/posix_types.h>, with
 * the per-architecture widths there, so this one only includes that.
 *
 * Found building Linux's host tools on site (tools/include/linux/types.h
 * includes it directly). feature-nodisx-linux-recipe
 */
#ifndef _CRTL_ASM_POSIX_TYPES_H
#define _CRTL_ASM_POSIX_TYPES_H

#include <linux/posix_types.h>

#endif
