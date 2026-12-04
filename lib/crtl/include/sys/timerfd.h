/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <sys/timerfd.h> -- timerfd_create/settime/gettime, a timer read
 * as a file descriptor (an 8-byte expiry count per read). Thin syscalls.
 * Without it, a program including it took the host's header and its calls
 * linked the host glibc dynamically: Rainyday's evtest and efaulttest came
 * out as dynamic ELFs. feature-crtl-timerfd-and-fsuid
 */
#ifndef PXX_CRTL_SYS_TIMERFD_H
#define PXX_CRTL_SYS_TIMERFD_H 1

#include <time.h>

#define TFD_TIMER_ABSTIME        1
#define TFD_TIMER_CANCEL_ON_SET  2
#define TFD_CLOEXEC              02000000
#define TFD_NONBLOCK             04000

int timerfd_create(int clockid, int flags);
int timerfd_settime(int fd, int flags, const struct itimerspec *new_value,
                    struct itimerspec *old_value);
int timerfd_gettime(int fd, struct itimerspec *cur);

#endif
