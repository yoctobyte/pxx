/* gcc half of test-c-long-double-mixed-link (see c_long_double_mixed_link_pxx.c). */
#include <stdio.h>
struct ldrec { char c; long double v; int i; };
long double ld_twice(long double v);
long double ld_sum(int a, long double b, double c, long double d, int e);
long double ld_field(const struct ldrec *r);
void ld_set(struct ldrec *r, long double v);
struct ldrec ld_make(long double v, int i);
long double ld_byval(struct ldrec r);
long double ld_relay(long double v);
long double ld_many(long double, long double, long double, long double, long double,
                    long double, long double, long double, long double);
double ld_va(int n, ...);
long double g_scale(long double v, int k) { return v * k; }
int main(void)
{
    struct ldrec r = { 'a', 1.25L, 4 }, m;
    printf("twice %.3Lf\n", ld_twice(1.5L));
    printf("sum %.3Lf\n", ld_sum(1, 2.5L, 3.25, 4.125L, 5));
    printf("field %.3Lf\n", ld_field(&r));
    ld_set(&r, 7.75L); printf("set %c %.3Lf %d\n", r.c, r.v, r.i);
    m = ld_make(6.5L, 11); printf("make %c %.3Lf %d\n", m.c, m.v, m.i);
    printf("byval %.3Lf\n", ld_byval(m));
    printf("relay %.3Lf\n", ld_relay(2.0L));
    printf("many %.3Lf\n", ld_many(1, 2, 3, 4, 5, 6, 7, 8, 9));
    printf("va %.3f\n", ld_va(3, 1.5L, 2.25L, 3.125L));
    return 0;
}
