/* -static: a libc name crtl does not define is an error naming it, not a
   silent dynamic link against the host libc (a binary with an ELF
   interpreter is "not found" where there is no ld.so). Without -static the
   same program links the host libc and runs, with a warning.
   feature-c-a-static-build-refuses-a-host-libc-symbol */
#include <stdio.h>
int ecvt_r(double, int, int *, int *, char *, size_t);
int main(void)
{
    char b[32];
    int d, s;
    ecvt_r(1.5, 3, &d, &s, b, sizeof b);
    printf("%s %d\n", b, d);
    return 0;
}
