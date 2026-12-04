/* SPDX-License-Identifier: Zlib */
/* C runtime: POSIX message queues (see <mqueue.h>), the kernel's calls.
   umbrella-rainyday-user-unit-tests-built-by-pxx */
#include <mqueue.h>
#include <errno.h>
#include <stdarg.h>
#include <unistd.h>
#include <sys/syscall.h>

#ifdef SYS_mq_open
mqd_t mq_open(const char *name, int oflag, ...)
{
  mode_t mode = 0;
  struct mq_attr *attr = 0;
  if (name[0] != '/') { errno = EINVAL; return -1; }
  if (oflag & O_CREAT) {
    va_list ap;
    va_start(ap, oflag);
    mode = (mode_t)va_arg(ap, int);
    attr = va_arg(ap, struct mq_attr *);
    va_end(ap);
  }
  return (mqd_t)syscall(SYS_mq_open, (long)(name + 1), (long)oflag, (long)mode, (long)attr);
}

int mq_close(mqd_t mqdes) { return close(mqdes); }

int mq_unlink(const char *name)
{
  if (name[0] != '/') { errno = EINVAL; return -1; }
  return (int)syscall(SYS_mq_unlink, (long)(name + 1));
}

int mq_timedsend(mqd_t mqdes, const char *msg, size_t len, unsigned int prio,
                 const struct timespec *abstime)
{
  return (int)syscall(SYS_mq_timedsend, (long)mqdes, (long)msg, (long)len, (long)prio,
                      (long)abstime);
}

int mq_send(mqd_t mqdes, const char *msg, size_t len, unsigned int prio)
{
  return mq_timedsend(mqdes, msg, len, prio, 0);
}

ssize_t mq_timedreceive(mqd_t mqdes, char *msg, size_t len, unsigned int *prio,
                        const struct timespec *abstime)
{
  return (ssize_t)syscall(SYS_mq_timedreceive, (long)mqdes, (long)msg, (long)len, (long)prio,
                          (long)abstime);
}

ssize_t mq_receive(mqd_t mqdes, char *msg, size_t len, unsigned int *prio)
{
  return mq_timedreceive(mqdes, msg, len, prio, 0);
}

int mq_notify(mqd_t mqdes, const struct sigevent *sev)
{
  return (int)syscall(SYS_mq_notify, (long)mqdes, (long)sev);
}

int mq_setattr(mqd_t mqdes, const struct mq_attr *newattr, struct mq_attr *oldattr)
{
  return (int)syscall(SYS_mq_getsetattr, (long)mqdes, (long)newattr, (long)oldattr);
}

int mq_getattr(mqd_t mqdes, struct mq_attr *attr)
{
  return mq_setattr(mqdes, 0, attr);
}
#else
mqd_t mq_open(const char *name, int oflag, ...) { (void)name; (void)oflag; errno = ENOSYS; return -1; }
int mq_close(mqd_t mqdes) { return close(mqdes); }
int mq_unlink(const char *name) { (void)name; errno = ENOSYS; return -1; }
int mq_send(mqd_t d, const char *m, size_t l, unsigned int p) { (void)d; (void)m; (void)l; (void)p; errno = ENOSYS; return -1; }
int mq_timedsend(mqd_t d, const char *m, size_t l, unsigned int p, const struct timespec *t) { (void)d; (void)m; (void)l; (void)p; (void)t; errno = ENOSYS; return -1; }
ssize_t mq_receive(mqd_t d, char *m, size_t l, unsigned int *p) { (void)d; (void)m; (void)l; (void)p; errno = ENOSYS; return -1; }
ssize_t mq_timedreceive(mqd_t d, char *m, size_t l, unsigned int *p, const struct timespec *t) { (void)d; (void)m; (void)l; (void)p; (void)t; errno = ENOSYS; return -1; }
int mq_notify(mqd_t d, const struct sigevent *s) { (void)d; (void)s; errno = ENOSYS; return -1; }
int mq_getattr(mqd_t d, struct mq_attr *a) { (void)d; (void)a; errno = ENOSYS; return -1; }
int mq_setattr(mqd_t d, const struct mq_attr *n, struct mq_attr *o) { (void)d; (void)n; (void)o; errno = ENOSYS; return -1; }
#endif
