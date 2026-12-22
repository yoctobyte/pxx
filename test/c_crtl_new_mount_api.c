/* the new mount API links from crtl: fsopen either opens or refuses with an errno */
#include <stdio.h>
#include <errno.h>
#include <unistd.h>
#include <sys/mount.h>
int main(void)
{
  struct mount_attr ma = { 0 };
  int fd = fsopen("tmpfs", FSOPEN_CLOEXEC);
  int e = errno;
  printf("%s %d %d\n", fd >= 0 || e == EPERM || e == ENOSYS ? "ok" : "bad", (int) sizeof ma, FSCONFIG_CMD_CREATE);
  if (fd >= 0) close(fd);
  (void) open_tree; (void) mount_setattr; (void) fsmount; (void) fsconfig; (void) move_mount; (void) fspick;
  return 0;
}
