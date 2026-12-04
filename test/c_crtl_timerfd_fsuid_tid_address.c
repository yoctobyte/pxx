/* <sys/timerfd.h> and <sys/fsuid.h> from crtl (they took the host's headers
   and linked glibc dynamically: Rainyday's evtest, efaulttest, credtest and
   captest came out with an ELF interpreter), and the main thread's
   set_tid_address (prctl PR_GET_TID_ADDRESS). Against gcc.
   feature-crtl-timerfd-and-fsuid */
#include <stdint.h>
#include <stdio.h>
#include <sys/fsuid.h>
#include <sys/prctl.h>
#include <sys/timerfd.h>
#include <time.h>
#include <unistd.h>

int main(void)
{
    struct itimerspec its = { { 0, 0 }, { 0, 20000000 } }, cur;
    uint64_t exp = 0;
    int fd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC);
    int *tidp = 0;
    int u, g;
    printf("create: %d\n", fd >= 0);
    printf("settime: %d\n", timerfd_settime(fd, 0, &its, 0));
    printf("gettime armed: %d\n", timerfd_gettime(fd, &cur) == 0 &&
           (cur.it_value.tv_sec || cur.it_value.tv_nsec));
    u = (int)read(fd, &exp, sizeof exp);
    printf("read: %d %llu\n", u, (unsigned long long)exp);
    printf("gettime disarmed: %d\n", timerfd_gettime(fd, &cur) == 0 &&
           !cur.it_value.tv_sec && !cur.it_value.tv_nsec);
    its.it_interval.tv_nsec = 5000000;
    its.it_value.tv_sec = 0; its.it_value.tv_nsec = 5000000;
    timerfd_settime(fd, 0, &its, 0);
    usleep(30000);
    read(fd, &exp, sizeof exp);
    printf("periodic: %d\n", exp >= 3);
    close(fd);
    printf("bad clock: %d\n", timerfd_create(4242, 0) == -1);
    u = setfsuid(-1);
    g = setfsgid(-1);
    printf("fsuid asks: %d %d\n", u == (int)geteuid(), g == (int)getegid());
    printf("tid address: %d\n", prctl(PR_GET_TID_ADDRESS, &tidp) == 0 && tidp != 0);
    return 0;
}
