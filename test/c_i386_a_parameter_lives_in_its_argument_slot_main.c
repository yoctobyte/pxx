/* gcc -m32 side of c_i386_a_parameter_lives_in_its_argument_slot.c */
#include <stdio.h>

int ps_modify(int a, int b);
int ps_address(int a);
char *ps_ptr(char *s, int n);
long long ps_mixed(char c, long long w, int i, short h, unsigned u);
int ps_recurse(int n, int acc);

void bump(int *p) { *p = *p * 3 + 1; }

int main(void)
{
    static char text[] = "parameters";
    printf("%d %d %s %lld %d\n", ps_modify(5, 7), ps_address(4), ps_ptr(text, 4),
           ps_mixed(3, 10000000000LL, 50, -2, 7u), ps_recurse(10, 0));
    return 0;
}
