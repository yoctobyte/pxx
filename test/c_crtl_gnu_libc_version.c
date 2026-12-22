/* <gnu/libc-version.h>: crtl is not glibc, so the version is empty */
#include <stdio.h>
#include <gnu/libc-version.h>
int main(void) { printf("[%s] [%s]\n", gnu_get_libc_version(), gnu_get_libc_release()); return 0; }
