/* systemd census tail, batch 3: epoll_pwait2, putspent, and the AT_* keys
   from <elf.h> alone (coredump-util.c). */
#define _GNU_SOURCE 1
#include <elf.h>
#include <sys/epoll.h>
#include <shadow.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
int main(void) {
  int ep = epoll_create1(EPOLL_CLOEXEC), p[2]; struct epoll_event ev = {0}, out[2];
  struct timespec zero = {0, 0}, ms = {0, 1000000};
  if (ep < 0 || pipe(p)) return 1;
  ev.events = EPOLLIN; ev.data.fd = p[0];
  epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &ev);
  int a = epoll_pwait2(ep, out, 2, &zero, NULL);
  if (write(p[1], "x", 1) != 1) return 1;
  int b = epoll_pwait2(ep, out, 2, &ms, NULL);
  printf("epoll %d %d %d\n", a, b, out[0].data.fd == p[0]);
  struct spwd sp = { "u", "!", 19000, 0, 99999, 7, -1, -1, (unsigned long)-1 };
  putspent(&sp, stdout);
  sp.sp_inact = 3; sp.sp_flag = 0;
  putspent(&sp, stdout);
  printf("at %d %d %d %d\n", AT_SECURE, AT_UID, AT_RANDOM, AT_SYSINFO_EHDR);
  return 0;
}
