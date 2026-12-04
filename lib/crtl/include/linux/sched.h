/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <linux/sched.h> -- the clone(2) flags.
 *
 * Written for pxx from the kernel's documented ABI (the numbers are the ABI,
 * checked against a gcc build over the system header on x86-64 and i386);
 * only what userland tools reach. Without it a native x86-64 build silently
 * took the HOST's copy and every cross target failed to find one.
 * Found building toybox (feature-c-toybox-builds-with-pxx).
 */
#ifndef PXX_CRTL_LINUX_SCHED_H
#define PXX_CRTL_LINUX_SCHED_H 1

#include <sched.h>   /* which already spells the CLONE_* set */

/* clone3(2)'s argument block, the kernel's layout: eleven 64-bit fields,
   whatever the target's word size. umbrella-rainyday-user-unit-tests-built-by-pxx */
#ifndef CLONE_CLEAR_SIGHAND
#define CLONE_CLEAR_SIGHAND  0x100000000ULL
#endif
#ifndef CLONE_INTO_CGROUP
#define CLONE_INTO_CGROUP    0x200000000ULL
#endif
#define CLONE_NEWTIME        0x00000080
#define CLONE_ARGS_SIZE_VER0 64
#define CLONE_ARGS_SIZE_VER1 80
#define CLONE_ARGS_SIZE_VER2 88
struct clone_args {
  unsigned long long flags;
  unsigned long long pidfd;
  unsigned long long child_tid;
  unsigned long long parent_tid;
  unsigned long long exit_signal;
  unsigned long long stack;
  unsigned long long stack_size;
  unsigned long long tls;
  unsigned long long set_tid;
  unsigned long long set_tid_size;
  unsigned long long cgroup;
};

#endif
