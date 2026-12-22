/* gcc-built main for c_fpic_shared_library_lib.c: calls into the pxx .so,
   reads its exported thread-local, and frees a string the library malloc'd */
#include <stdio.h>
#include <stdlib.h>
extern __thread int shared_tls;
int lib_bump(void);
int lib_fmt(char *buf, int n);
char *lib_owned(void);
int main(void)
{
    char b[64];
    int a = lib_bump();
    char *s = lib_owned();
    lib_fmt(b, sizeof b);
    printf("%d %s %d %s\n", a, b, shared_tls, s);
    free(s);
    return 0;
}
