/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <linux/types.h> -- the kernel's fixed-width spellings.
 *
 * A PARTIAL SHADOW, for the reason <linux/fs.h> gives: a cross target has no
 * host UAPI tree, so "the kernel's to ship" becomes "nobody's". This one is
 * pure typedefs and carries no ABI decision of its own -- __u32 is uint32_t on
 * every target crtl builds for, and the __le/__be aliases are annotations the
 * kernel's sparse checker reads, not distinct types.
 *
 * __kernel_* are the names UAPI headers use for the types the SYSCALL
 * interface passes, which is why they are here rather than in <sys/types.h>:
 * they follow the kernel's width for the target, not the C library's.
 *
 * Found attempting busybox on i386: 3 translation units (watchdog, ip,
 * libiproute/utils) stop at this include.
 * feature-c-corpus-busybox-i386-the-second-architecture
 */
#ifndef _CRTL_LINUX_TYPES_H
#define _CRTL_LINUX_TYPES_H

#include <stdint.h>
#include <asm/types.h>

/* on __u16/__u32/__u64 as Linux's own, not on <stdint.h>: __u64 is long long
   on every arch while uint64_t is long on LP64, and e2fsprogs' ext2_types.h
   redeclares these as Linux has them ("conflicting types for __le64") */
typedef __u16 __le16;
typedef __u16 __be16;
typedef __u32 __le32;
typedef __u32 __be32;
typedef __u64 __le64;
typedef __u64 __be64;

/* the 8-byte-aligned u64 the uapi structs use so that i386 and x86-64 agree
   on their layout (linux/gpio.h, linux/sched.h's clone_args) */
#define __aligned_u64  __u64 __attribute__((aligned(8)))
#define __aligned_be64 __be64 __attribute__((aligned(8)))
#define __aligned_le64 __le64 __attribute__((aligned(8)))

typedef __u16 __sum16;
typedef __u32 __wsum;

/* sparse's annotations, empty for a compiler (Linux: unless __CHECKER__).
   <sound/asound.h>'s `typedef int __bitwise snd_pcm_state_t;` otherwise
   named the typedef __bitwise (Nodisx usbhid's alsa.c, uac.c) */
#ifndef __bitwise
#define __bitwise
#endif
#ifndef __bitwise__
#define __bitwise__ __bitwise
#endif

/* the __kernel_* POSIX types, as the kernel's own <linux/types.h> does */
#include <linux/posix_types.h>

/* the kernel's home for this one is <linux/socket.h>; rtnetlink.h's struct
   rtvia uses it, and its member was silently dropped until an unknown type
   name became an error */
typedef unsigned short __kernel_sa_family_t;

/* __kernel_old_dev_t HAS THREE DIFFERENT WIDTHS and the name says nothing
   about which: `unsigned long' on x86-64 (asm/posix_types_64.h), `unsigned
   short' on i386 (posix_types_32.h), and `unsigned int' for everyone falling
   through to asm-generic. It is the pre-2.6 device number and survives only
   because `struct loop_info' -- the 32-bit LOOP_GET_STATUS -- has two of them.
   Getting it wrong does not fail: on x86-64 a 16-bit version moves lo_inode
   and everything after it, and the ioctl returns a backing inode read out of
   the middle of the struct. Measured against this box's headers, 2026-09-02:
   sizeof(struct loop_info) is 168 with the right width and 160 with the
   short. */
#if defined(__x86_64__)
typedef unsigned long  __kernel_old_dev_t;
#elif defined(__i386__)
typedef unsigned short __kernel_old_dev_t;
#else
typedef unsigned int   __kernel_old_dev_t;
#endif

#endif
