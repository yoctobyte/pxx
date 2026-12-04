/* SPDX-License-Identifier: Zlib */
/* C runtime: <ucontext.h> -- the types, from <sys/ucontext.h>. Without it a
   build took the host's, which pulled in crtl's <sys/ucontext.h> anyway but
   declared getcontext and friends, which crtl does not implement (and does
   not declare here: a call is a link error, not a crash).
   feature-c-inline-asm-int3-not-and-rainyday-units */
#ifndef PXX_CRTL_UCONTEXT_H
#define PXX_CRTL_UCONTEXT_H 1
#include <sys/ucontext.h>
#endif
