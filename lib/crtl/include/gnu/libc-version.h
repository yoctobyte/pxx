/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <gnu/libc-version.h>. This runtime is not glibc, so both answers
 * are the empty string, as confstr(_CS_GNU_LIBC_VERSION) refuses: a program
 * that asks (systemd's ConditionVersion=glibc) then sees "no glibc", which is
 * what systemd's own musl shim answers too. Found linking libudev from pxx
 * objects (umbrella-pxx-compiles-systemd).
 */
#ifndef _CRTL_GNU_LIBC_VERSION_H
#define _CRTL_GNU_LIBC_VERSION_H

const char *gnu_get_libc_version(void);
const char *gnu_get_libc_release(void);

#endif
