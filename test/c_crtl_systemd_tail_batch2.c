/* systemd census tail, batch 2: splice/tee, POSIX timers, strerrorname_np,
   malloc_trim/malloc_info, putpwent, NI_IDN, getauxval, ETH_P_8021Q through
   <net/ethernet.h>, the audit message types. */
#define _GNU_SOURCE 1
#include <fcntl.h>
#include <time.h>
#include <signal.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <pwd.h>
#include <netdb.h>
#include <unistd.h>
#include <sys/auxv.h>
#include <net/ethernet.h>
#include <linux/audit.h>
static volatile int fired = 0;
static void on_alrm(int s) { (void)s; fired++; }
int main(void) {
  int a[2], b[2]; char buf[8] = {0};
  if (pipe(a) || pipe(b)) return 1;
  if (write(a[1], "hello", 5) != 5) return 1;
  ssize_t n = splice(a[0], NULL, b[1], NULL, 5, SPLICE_F_MOVE);
  ssize_t r = read(b[0], buf, sizeof buf - 1);
  printf("splice %d %d %s\n", (int)n, (int)r, buf);
  signal(SIGALRM, on_alrm);
  struct sigevent sev; memset(&sev, 0, sizeof sev);
  sev.sigev_notify = SIGEV_SIGNAL; sev.sigev_signo = SIGALRM;
  timer_t id; struct itimerspec its = {{0, 0}, {0, 20000000}}, cur;
  int tc = timer_create(CLOCK_MONOTONIC, &sev, &id);
  int ts = timer_settime(id, 0, &its, NULL);
  while (!fired) pause();
  int tg = timer_gettime(id, &cur);
  printf("timer %d %d %d %d %d %d\n", tc, ts, tg, fired, (int)cur.it_value.tv_sec, timer_delete(id));
  printf("names %s %s %s %s %d %d\n", strerrorname_np(2), strerrorname_np(11), strerrorname_np(95),
         strerrordesc_np(2), strerrorname_np(-1) == NULL, strerrorname_np(4000) == NULL);
  FILE *f = tmpfile(); char line[200] = {0};
  struct passwd pw = { "u", "x", 1000, 100, "Gecos", "/home/u", "/bin/sh" };
  putpwent(&pw, f); rewind(f); if (!fgets(line, sizeof line, f)) return 1;
  printf("pw %s", line);
  printf("malloc %d %d\n", malloc_trim(0) >= 0, malloc_info(0, f) == 0);
  fclose(f);
  printf("ni %d auxv %d %d %d %d\n", NI_IDN, getauxval(AT_RANDOM) != 0, (int)getauxval(AT_SECURE),
         getauxval(AT_PAGESZ) == (unsigned long)sysconf(_SC_PAGESIZE), getauxval(AT_PHNUM) > 0);
  printf("eth %#x %#x audit %d %d %d\n", ETH_P_8021Q, ETH_P_8021AD, AUDIT_GET, AUDIT_USER_AVC, AUDIT_FIRST_USER_MSG);
  return 0;
}
