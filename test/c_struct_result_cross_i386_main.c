/* The gcc half of the i386 struct-result row (see c_struct_result_cross_i386_pxx.c). */
#include <stdio.h>
struct r3 { char c; double v; int i; };
struct r2 { int a, b; };
struct r3 p_mk(double v, int i);
struct r2 p_pair(int a, int b);
int p_relay(int i);
struct r3 g_mk(double v, int i) { struct r3 r = { 'g', v, i }; return r; }
int main(void)
{
    struct r3 r = p_mk(6.5, 11);
    struct r2 q = p_pair(3, 4);
    printf("mk %c %.3f %d\n", r.c, r.v, r.i);
    printf("pair %d %d\n", q.a, q.b);
    printf("relay %d\n", p_relay(2));
    return 0;
}
