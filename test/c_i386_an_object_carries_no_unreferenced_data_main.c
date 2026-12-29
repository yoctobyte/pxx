/* gcc -m32 side of c_i386_an_object_carries_no_unreferenced_data.c */
#include <stdio.h>

int od_a = 5, od_b = 7;
short od_c = -3;
int od_twice(int x) { return 2 * x; }
int od_inc(int x) { return x + 1; }
int od_run(int k);

int main(void)
{
    printf("%d\n", od_run(9));
    return 0;
}
