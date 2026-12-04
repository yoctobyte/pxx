/* SPDX-License-Identifier: Zlib */
/* <sys/syslog.h>: glibc's real home of the syslog API, which <syslog.h>
   only includes. crtl's lives in <syslog.h>, so this is the other way round.
   Without it a program that names <sys/syslog.h> (systemd's acl-util.c,
   gcrypt-util.c, blkid-util.c through a library header) reached the HOST's,
   which pulls glibc's bits/floatn.h and its __GNUC_PREREQ #if.
   feature-crtl-sys-syslog-h */
#ifndef PXX_CRTL_SYS_SYSLOG_H
#define PXX_CRTL_SYS_SYSLOG_H 1
#include <syslog.h>
#endif
