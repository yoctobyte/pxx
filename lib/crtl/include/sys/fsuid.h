/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <sys/fsuid.h> -- setfsuid/setfsgid, the file-system ids. Each
 * returns the previous id whatever happened (setfsuid(-1) only asks), as
 * glibc. These are per-thread in the kernel and glibc does not broadcast
 * them, so neither does crtl. Rainyday's credtest and captest linked the host
 * glibc dynamically without it. feature-crtl-timerfd-and-fsuid
 */
#ifndef PXX_CRTL_SYS_FSUID_H
#define PXX_CRTL_SYS_FSUID_H 1

#include <sys/types.h>

int setfsuid(uid_t uid);
int setfsgid(gid_t gid);

#endif
