/* pidfd_spawn / pidfd_spawnp (a pidfd for the child, waitid P_PIDFD on it),
   their errors, the cgroup attribute's round trip, putgrent, and crypt_ra
   (crypt_r with a scratch area it allocates): the last systemd census tail
   names. */
#define _GNU_SOURCE 1
#include <spawn.h>
#include <grp.h>
#include <crypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>
#ifndef P_PIDFD
#define P_PIDFD 3
#endif
extern char **environ;
static void run(int usep, const char *file, char *const argv[]) {
  int fd = -1;
  int r = usep ? pidfd_spawnp(&fd, file, NULL, NULL, argv, environ)
               : pidfd_spawn(&fd, file, NULL, NULL, argv, environ);
  if (r) { printf("%s r=%s\n", file, strerror(r)); return; }
  siginfo_t si; memset(&si, 0, sizeof si);
  int w = waitid(P_PIDFD, fd, &si, WEXITED);
  printf("%s fd=%d cloexec=%d w=%d code=%d status=%d\n", file, fd >= 0,
         (fcntl(fd, F_GETFD) & FD_CLOEXEC) != 0, w, si.si_code == CLD_EXITED, si.si_status);
  close(fd);
}
int main(void) {
  run(0, "/bin/true", (char *[]){ "true", NULL });
  run(1, "sh", (char *[]){ "sh", "-c", "exit 3", NULL });
  run(0, "/nonexistent/prog", (char *[]){ "x", NULL });
  posix_spawnattr_t a; int cg = 0;
  posix_spawnattr_init(&a);
  posix_spawnattr_getcgroup_np(&a, &cg);
  posix_spawnattr_setcgroup_np(&a, 42);
  int cg2; posix_spawnattr_getcgroup_np(&a, &cg2);
  printf("cgroup %d %d %d\n", cg2, posix_spawnattr_setflags(&a, POSIX_SPAWN_SETCGROUP), POSIX_SPAWN_SETCGROUP);
  posix_spawnattr_destroy(&a);
  struct group g = { "staff", "x", 50, (char *[]){ "ann", "bo", NULL } };
  struct group e = { "empty", NULL, 7, (char *[]){ NULL } };
  putgrent(&g, stdout); putgrent(&e, stdout);
  void *data = NULL; int size = 0;
  char *h1 = crypt_ra("secret", "$6$saltsaltsaltsalt", &data, &size);
  printf("%s %d\n", h1, size >= (int)sizeof(struct crypt_data));
  char *h2 = crypt_ra("secret", "$5$rounds=6000$abc", &data, &size);
  printf("%s\n", h2);
  free(data);
  return 0;
}
