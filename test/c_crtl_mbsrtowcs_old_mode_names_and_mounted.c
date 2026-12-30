/* Three names ntfs-3g's build wants from the C library:
   - S_IREAD/S_IWRITE/S_IEXEC, the old names of the owner's mode bits;
   - MOUNTED, the mounted-table path of <mntent.h>;
   - mbsrtowcs, a string through mbrtowc that leaves *src where it stopped.
   In the C locale (ASCII) every case below prints what glibc prints. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <wchar.h>
#include <sys/stat.h>
#include <mntent.h>

static void show(const wchar_t *w, size_t n)
{
    size_t i;
    printf("[");
    for (i = 0; i < n; i++)
        printf("%c", (char)w[i]);
    printf("]");
}

int main(void)
{
    wchar_t buf[8];
    const char *text = "disk";
    const char *src;
    const char *bad = "ok\xe9no";
    mbstate_t st;
    size_t r;

    printf("modes %o %o %o same %d\n", S_IREAD, S_IWRITE, S_IEXEC,
           S_IREAD == S_IRUSR && S_IWRITE == S_IWUSR && S_IEXEC == S_IXUSR);
    printf("mounted %s\n", MOUNTED);

    /* the whole string: its length, a L'\0' after it, *src NULL */
    memset(&st, 0, sizeof st);
    src = text;
    r = mbsrtowcs(buf, &src, 8, &st);
    printf("whole %d", (int)r);
    show(buf, r);
    printf(" end0 %d srcnull %d\n", buf[r] == 0, src == NULL);

    /* stopped by len: *src at the first byte not converted */
    memset(&st, 0, sizeof st);
    src = text;
    r = mbsrtowcs(buf, &src, 2, &st);
    printf("short %d", (int)r);
    show(buf, r);
    printf(" rest %s\n", src);

    /* no dst: the length only, *src unchanged, len not counted */
    src = text;
    r = mbsrtowcs(NULL, &src, 1, NULL);
    printf("count %d same %d\n", (int)r, src == text);

    /* a byte the C locale has no character for */
    memset(&st, 0, sizeof st);
    src = bad;
    errno = 0;
    r = mbsrtowcs(buf, &src, 8, &st);
    printf("bad %d eilseq %d at %d\n", (int)r, errno == EILSEQ, (int)(src - bad));
    return 0;
}
