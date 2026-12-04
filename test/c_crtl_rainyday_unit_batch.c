/* crtl gaps from Rainyday's user/ unit tests built with pxx
   (umbrella-rainyday-user-unit-tests-built-by-pxx), against gcc: each new
   function answers as glibc's does. Outputs are facts, not values that
   differ run to run. Every call is made before the printf that reports it:
   argument evaluation order is unspecified. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/timex.h>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>

static volatile int fired;
static void on_timer(union sigval v) { fired += v.sival_int; }

int main(void)
{
    long P = sysconf(_SC_PAGESIZE);
    char *m = mmap(0, 4 * P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    unsigned char vec[4];
    m[0] = 1; m[2 * P] = 1;
    int rc = mincore(m, 4 * P, vec);
    printf("mincore: %d %d %d\n", rc, vec[0] & 1, vec[2] & 1);
    rc = munmap(m + 1, P);
    printf("munmap errno: %d %d\n", rc, errno == EINVAL);
    munmap(m, 4 * P);

    char src[16] = "process_vm", dst[16] = "";
    struct iovec l = { dst, 11 }, r = { src, 11 };
    long n = (long)process_vm_readv(getpid(), &l, 1, &r, 1, 0);
    printf("process_vm_readv: %ld '%s'\n", n, dst);

    struct timespec ts;
    printf("rr_interval: %d\n", sched_rr_get_interval(0, &ts));
    unsigned cpu = 999;
    rc = getcpu(&cpu, 0);
    printf("getcpu: %d %d\n", rc, cpu < 4096);
    printf("sched_getcpu: %d\n", sched_getcpu() >= 0);
    clockid_t c;
    rc = clock_getcpuclockid(getpid(), &c);
    printf("cpuclock: %d %d\n", rc, clock_gettime(c, &ts));
    printf("cpuclock none: %d\n", clock_getcpuclockid(0x7ffffff0, &c) == ESRCH);
    rc = pthread_getcpuclockid(pthread_self(), &c);
    printf("thread cpuclock: %d %d\n", rc, clock_gettime(c, &ts));
    struct timeval old;
    printf("adjtime read: %d\n", adjtime(0, &old));
    errno = 0;
    rc = setdomainname("x", 1);
    printf("setdomainname: %d %d\n", rc, errno == EPERM);

    ualarm(500000, 0);
    useconds_t left = ualarm(0, 0);
    printf("ualarm left: %d\n", left > 400000 && left <= 500000);

    char path[] = "/tmp/crtl_batch_XXXXXX";
    int fd = mkstemp(path);
    unlink(path);
    printf("readahead: %ld\n", (long)readahead(fd, 0, 4096));
    char w[6] = "ab4gib", rb[7] = "";
    struct iovec wv = { w, 6 }, rv = { rb, 6 };
    off_t far = (off_t)5 << 30;                       /* past 4 GiB, sparse */
    printf("pwritev 5GiB: %ld\n", (long)pwritev(fd, &wv, 1, far));
    n = (long)preadv(fd, &rv, 1, far);
    printf("preadv 5GiB: %ld '%s'\n", n, rb);
    memset(rb, 0, sizeof rb);
    n = (long)preadv2(fd, &rv, 1, far, 0);
    printf("preadv2: %ld '%s'\n", n, rb);
    printf("at 1GiB: %ld\n", (long)pread(fd, rb, 6, (off_t)1 << 30));
    close(fd);

    struct mq_attr at = { 0, 4, 32, 0, { 0 } }, got;
    mqd_t q = mq_open("/crtl_batch_q", O_CREAT | O_RDWR, 0600, &at);
    printf("mq_open: %d\n", q >= 0);
    rc = mq_open("crtl_batch_q", O_RDWR);
    printf("mq_open no slash: %d\n", rc == -1 && errno == EINVAL);
    mq_send(q, "low", 4, 1);
    mq_send(q, "high", 5, 9);
    mq_getattr(q, &got);
    char msg[32];
    unsigned pr;
    printf("mq curmsgs %ld maxmsg %ld msgsize %ld\n", got.mq_curmsgs, got.mq_maxmsg, got.mq_msgsize);
    n = (long)mq_receive(q, msg, 32, &pr);
    printf("mq_receive: %ld %s %u\n", n, msg, pr);
    struct timespec dl = { 0, 0 };
    mq_receive(q, msg, 32, &pr);
    printf("mq_timedreceive empty: %d\n", mq_timedreceive(q, msg, 32, &pr, &dl) == -1 && errno == ETIMEDOUT);
    mq_close(q);
    printf("mq_unlink: %d\n", mq_unlink("/crtl_batch_q"));

    int sv[2];
    socketpair(AF_UNIX, SOCK_DGRAM, 0, sv);
    struct mmsghdr out[2], in[3];
    struct iovec ov[2] = { { "one", 3 }, { "three", 5 } }, iv[3];
    char ib[3][8];
    memset(out, 0, sizeof out); memset(in, 0, sizeof in);
    for (int i = 0; i < 2; i++) { out[i].msg_hdr.msg_iov = &ov[i]; out[i].msg_hdr.msg_iovlen = 1; }
    for (int i = 0; i < 3; i++) { iv[i].iov_base = ib[i]; iv[i].iov_len = 8; in[i].msg_hdr.msg_iov = &iv[i]; in[i].msg_hdr.msg_iovlen = 1; }
    rc = sendmmsg(sv[0], out, 2, 0);
    printf("sendmmsg: %d %u %u\n", rc, out[0].msg_len, out[1].msg_len);
    rc = recvmmsg(sv[1], in, 3, MSG_DONTWAIT, 0);
    printf("recvmmsg: %d %u %u\n", rc, in[0].msg_len, in[1].msg_len);

    struct sigevent ev;
    memset(&ev, 0, sizeof ev);
    ev.sigev_notify = SIGEV_THREAD;
    ev.sigev_notify_function = on_timer;
    ev.sigev_value.sival_int = 5;
    timer_t t;
    printf("timer thread: %d\n", timer_create(CLOCK_MONOTONIC, &ev, &t));
    struct itimerspec its = { { 0, 20000000 }, { 0, 20000000 } };
    timer_settime(t, 0, &its, 0);
    for (int i = 0; i < 200 && fired < 15; i++) usleep(10000);
    printf("fired: %d\n", fired >= 15);
    printf("timer_delete: %d\n", timer_delete(t));
    int now = fired;
    usleep(100000);
    printf("stopped: %d\n", fired == now);
    printf("SHM_DEST %d MADV_COLD %d MSG_WAITFORONE %d\n", SHM_DEST, MADV_COLD, MSG_WAITFORONE);
    return 0;
}
