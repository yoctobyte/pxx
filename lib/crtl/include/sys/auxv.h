/* SPDX-License-Identifier: Zlib */
/* C runtime: <sys/auxv.h>: getauxval(3) and the AT_* keys (kernel values,
   include/uapi/linux/auxvec.h + the x86 AT_SYSINFO_EHDR). systemd reads
   AT_RANDOM, AT_SECURE and AT_PHDR/PHENT/PHNUM. feature-crtl-systemd-tail-batch-2 */
#ifndef PXX_CRTL_SYS_AUXV_H
#define PXX_CRTL_SYS_AUXV_H 1

#include <elf.h>   /* the AT_* keys live there, as in glibc */

unsigned long getauxval(unsigned long type);

#endif
