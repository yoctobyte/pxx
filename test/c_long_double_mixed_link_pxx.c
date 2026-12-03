/* The pxx half of test-c-long-double-mixed-link: compiled by pxx --emit-obj,
   linked into a gcc-compiled main (c_long_double_mixed_link_main.c). long
   double arguments (memory, 16-aligned, past the register banks), results
   (st0), a struct holding one by pointer, by value and as a result, a call
   back into gcc code, and va_arg. bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc */
#include <stdarg.h>
struct ldrec { char c; long double v; int i; };
extern long double g_scale(long double v, int k);
long double ld_twice(long double v) { return v * 2; }
long double ld_sum(int a, long double b, double c, long double d, int e) { return a + b + c + d + e; }
long double ld_field(const struct ldrec *r) { return r->v + r->i; }
void ld_set(struct ldrec *r, long double v) { r->v = v; r->c = 'z'; r->i = 9; }
struct ldrec ld_make(long double v, int i) { struct ldrec r = { 'm', v, i }; return r; }
long double ld_byval(struct ldrec r) { return r.v * 10 + r.i; }
long double ld_relay(long double v) { return g_scale(v, 3) + 1; }
long double ld_many(long double a, long double b, long double c, long double d, long double e,
                    long double f, long double g, long double h, long double i)
{ return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + g * 7 + h * 8 + i * 9; }
double ld_va(int n, ...)
{
    va_list ap; long double s = 0; va_start(ap, n);
    for (int k = 0; k < n; k++) s += va_arg(ap, long double);
    va_end(ap);
    return (double)s;
}
