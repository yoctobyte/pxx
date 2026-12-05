/* open()/openat() read their mode argument for O_TMPFILE as well as for
   O_CREAT, as glibc does: the unnamed file gets that mode. Rainyday's
   user/tmpfiletest.c saw mode 0.
   bug-crtl-open-drops-the-mode-for-o-tmpfile */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static void show(const char *what, int fd)
{
    struct stat st;
    if (fd < 0) { printf("%s: unsupported here\n", what); return; }
    fstat(fd, &st);
    printf("%s: mode %o links %d\n", what, (unsigned)(st.st_mode & 07777), (int)st.st_nlink);
    close(fd);
}

int main(void)
{
    umask(0);
    show("open", open("/tmp", O_TMPFILE | O_RDWR, 0640));
    show("openat", openat(AT_FDCWD, "/tmp", O_TMPFILE | O_RDWR, 0604));
    return 0;
}
