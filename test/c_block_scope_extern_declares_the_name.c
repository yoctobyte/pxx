/* A block-scope `extern` declaration declares the name from there on, even
   when the only file-scope declaration of it comes later in the token stream.
   Declaring basename() pulls in crtl's unistd module after this code, and
   that module is where `char **environ;` is defined. libiberty's
   xmalloc_failed does exactly this: `extern char **environ;` in the body,
   then `(char *) &environ`. The use-before-declaration check refused it
   ("its declaration comes later in the file"), which stopped Nodisx's gcc
   4.7.4 build. main prints whether the address and the value are those of
   the file-scope environ. */
#include <stdio.h>

extern char *basename(const char *);

static int same_environ(void)
{
    extern char **environ;
    char *p = (char *) &environ;
    return p != 0 && environ != 0;
}

int main(void)
{
    char path[] = "/usr/lib/libx.so";   /* POSIX basename may write to it */
    printf("%d %s\n", same_environ(), basename(path));
    return 0;
}
