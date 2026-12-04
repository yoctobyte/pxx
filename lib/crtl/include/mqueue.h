/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: <mqueue.h> -- POSIX message queues, over the kernel's mq_*
 * calls, as glibc. A queue name must start with '/'; the kernel is given the
 * name without it (EINVAL otherwise, as glibc). mqd_t is the descriptor.
 * struct mq_attr is the kernel's: four longs and four reserved.
 * umbrella-rainyday-user-unit-tests-built-by-pxx
 */
#ifndef _CRTL_MQUEUE_H
#define _CRTL_MQUEUE_H

#include <stddef.h>
#include <sys/types.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>

typedef int mqd_t;

struct mq_attr {
  long mq_flags;      /* 0 or O_NONBLOCK */
  long mq_maxmsg;
  long mq_msgsize;
  long mq_curmsgs;
  long __pad[4];
};

mqd_t   mq_open(const char *name, int oflag, ...);
int     mq_close(mqd_t mqdes);
int     mq_unlink(const char *name);
int     mq_send(mqd_t mqdes, const char *msg, size_t len, unsigned int prio);
int     mq_timedsend(mqd_t mqdes, const char *msg, size_t len, unsigned int prio,
                     const struct timespec *abstime);
ssize_t mq_receive(mqd_t mqdes, char *msg, size_t len, unsigned int *prio);
ssize_t mq_timedreceive(mqd_t mqdes, char *msg, size_t len, unsigned int *prio,
                        const struct timespec *abstime);
int     mq_notify(mqd_t mqdes, const struct sigevent *sev);
int     mq_getattr(mqd_t mqdes, struct mq_attr *attr);
int     mq_setattr(mqd_t mqdes, const struct mq_attr *newattr, struct mq_attr *oldattr);

#endif
