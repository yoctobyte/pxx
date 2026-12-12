/* crtl pieces cmake 3.31.9's bundled libuv and libarchive call, which were
   missing ("call to undeclared function" / "storage size of 'l' isn't
   known" / "undeclared identifier 'IPV6_RECVERR'"): futimesat, lchmod,
   pthread_setaffinity_np / pthread_getaffinity_np, struct linger,
   IP_RECVERR / IPV6_RECVERR, lutimes, ip_mreq_source / group_req /
   group_source_req and the MCAST_* numbers, readdir_r. Built with --threadsafe (<pthread.h>).
   feature-c-crtl-cmake-libuv-libarchive-gaps */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <dirent.h>
#include <string.h>

int main(void)
{
  char path[] = "/tmp/pxx_crtl_gapsXXXXXX";
  struct timeval tv[2];
  struct stat st;
  struct linger l;
  cpu_set_t set;
  int fd = mkstemp(path), r;

  if (fd < 0) { printf("mkstemp failed\n"); return 1; }
  close(fd);
  tv[0].tv_sec = 1000000000; tv[0].tv_usec = 0;
  tv[1].tv_sec = 1234567890; tv[1].tv_usec = 0;
  r = futimesat(AT_FDCWD, path, tv);
  stat(path, &st);
  printf("futimesat %d mtime %ld\n", r, (long)st.st_mtime);
  r = lchmod(path, 0640);
  stat(path, &st);
  /* the kernel may refuse a mode on the link path; on a plain file it works
     where fchmodat2 exists, else EOPNOTSUPP like glibc */
  printf("lchmod %s\n", (r == 0 && (st.st_mode & 0777) == 0640) || r == -1 ? "ok" : "bad");
  tv[1].tv_sec = 1111111111;
  r = lutimes(path, tv);
  stat(path, &st);
  printf("lutimes %d mtime %ld\n", r, (long)st.st_mtime);
  unlink(path);

  CPU_ZERO(&set);
  r = pthread_getaffinity_np(pthread_self(), sizeof set, &set);
  printf("getaffinity %d count>0 %d\n", r, CPU_COUNT(&set) > 0);
  r = pthread_setaffinity_np(pthread_self(), sizeof set, &set);
  printf("setaffinity %d\n", r);

  l.l_onoff = 1; l.l_linger = 5;
  printf("linger %zu %d %d\n", sizeof l, l.l_onoff, l.l_linger);
  printf("recverr %d %d\n", IP_RECVERR, IPV6_RECVERR);
  printf("mreq %zu %zu %zu %zu %d %d\n", sizeof(struct ip_mreq_source),
         sizeof(struct group_req), sizeof(struct group_source_req),
         offsetof(struct group_source_req, gsr_source),
         MCAST_JOIN_SOURCE_GROUP, MCAST_LEAVE_SOURCE_GROUP);
  {
    DIR *dir = opendir("/");
    struct dirent ent, *res;
    int n = 0, dot = 0;
    while (dir && readdir_r(dir, &ent, &res) == 0 && res) {
      n++;
      if (strcmp(res->d_name, ".") == 0 && res == &ent) dot = 1;
    }
    if (dir) closedir(dir);
    printf("readdir_r entries>2 %d dot %d\n", n > 2, dot);
  }
  return 0;
}
