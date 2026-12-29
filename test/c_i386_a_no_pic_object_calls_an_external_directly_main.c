/* gcc -m32 side of c_i386_a_no_pic_object_calls_an_external_directly.c */
#include <stdio.h>

int ext_add(int a, int b) { return a + b; }
__attribute__((regparm(3))) int ext_mix(int a, int b, int c) { return a * b - c; }
int nd_run(int x);

int main(void)
{
    printf("%d\n", nd_run(10));
    return 0;
}
