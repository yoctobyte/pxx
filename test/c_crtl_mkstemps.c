/* mkstemps/mkostemps: the XXXXXX before a kept suffix is replaced, and the
   file is created; a template whose X run is not where the suffix length
   says is EINVAL. libiberty's make_temp_file needs mkstemps (gcc 4.7.4's
   driver and collect2, linked by pxx --link). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
static int shape(const char *t, const char *pfx, const char *sfx)
{
    size_t n = strlen(t), p = strlen(pfx), s = strlen(sfx);
    return n == p + 6 + s && strncmp(t, pfx, p) == 0 && strcmp(t + n - s, sfx) == 0
           && strstr(t, "XXXXXX") == NULL;
}
int main(void)
{
    char a[] = "/tmp/pxxmkstsXXXXXX.s", b[] = "/tmp/pxxmkstsXXXXXXab", bad[] = "/tmp/pxxXXXXXXabc";
    int fa = mkstemps(a, 2), fb = mkostemps(b, 2, O_CLOEXEC), fc;
    printf("%d %d %d %d\n", fa >= 0, shape(a, "/tmp/pxxmksts", ".s"), fb >= 0, shape(b, "/tmp/pxxmksts", "ab"));
    printf("%d %d\n", write(fa, "hi", 2) == 2, (fcntl(fb, F_GETFD) & FD_CLOEXEC) != 0);
    errno = 0;
    fc = mkstemps(bad, 2);
    printf("%d %d %d\n", fc, errno == EINVAL, strcmp(bad, "/tmp/pxxXXXXXXabc") == 0);
    close(fa); close(fb); unlink(a); unlink(b);
    return 0;
}
