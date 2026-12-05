/* riscv32 long double across a gcc object (test/c_long_double_mixed_link_rv32_gcc.c),
   linked by riscv32-esp-elf-gcc -nostdlib -static: arguments by reference,
   results through the hidden pointer in a0, the ninth argument on the stack,
   a call back into pxx, fields and globals both ways, the binary128 bytes of
   pxx's static data, a struct of long doubles by value (by reference, and
   past the eight argument registers), and va_arg of both, in both
   directions. The source and the expected output are the aarch64 test's,
   with the byte readers 64-bit (`unsigned long` is 32 bits here). Every value
   is exact in a double (precision is stage 2). Struct RESULTS are not here.
   bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc */
#include <stdio.h>
#include <stdarg.h>
struct P { long double a, b; };
struct M { char c; long double x; int i; };

long double c_pick(int which, long double a, double d, long double b, int k);
long double c_nine(long double a, long double b, long double c, long double d, long double e,
                   long double f, long double g, long double h, long double i9);
long double c_call(long double x);
long double c_field(struct M *m);
void c_store(struct M *m, long double v);
extern long double c_glob;
unsigned long long c_bits(long double v, int k);
unsigned long long c_pg(int k);
unsigned long long c_parr(int i, int k);
unsigned long long c_pm(int k);
int c_pmi(void);
long double c_pb(struct P p);
long double c_late(double a, double b, double c, double d, double e, double f, double g, struct P p, int k, struct P q);
long double c_mx(struct M m);
long double c_va(int n, ...);
long double c_vap(int n, ...);
long double c_to_pxx_va(void);
long double c_to_pxx_pb(void);

long double pg = 2.5L, parr[3] = { 1, -0.5L, 1e300 };
struct M pm = { 'x', 0.1L, 77 };
long double pxx_cb(long double a, int i, long double b) { return a * i + b; }
long double pxx_va(int n, ...) { va_list ap; va_start(ap, n); long double r = 0; for (int k = 0; k < n; k++) r += va_arg(ap, long double); va_end(ap); return r; }
long double pxx_pb(struct P p, int k, struct P q) { return k ? q.b - p.a : 0; }

int main(void)
{
    struct M m = { 'q', 2.75L, 5 };
    struct P q = { 3.0L, -7.75L }, r = { 0.5L, 0.25L };
    printf("pick %g %g\n", (double)c_pick(0, 1.25L, 9.0, -3.5L, 4), (double)c_pick(1, 1.25L, 9.0, -3.5L, 4));
    printf("nine %g call %g\n", (double)c_nine(1, 2, 3, 4, 5, 6, 7, 8, 9.5L), (double)c_call(1.5L));
    printf("field %g\n", (double)c_field(&m));
    c_store(&m, -0.125L); printf("store %g %d glob %g\n", (double)m.x, m.i, (double)c_glob);
    printf("bits %016llx %016llx\n", c_bits(1.0L / 3, 1), c_bits(1.0L / 3, 0));
    printf("pg %016llx %016llx\n", c_pg(1), c_pg(0));
    for (int i = 0; i < 3; i++) printf("arr%d %016llx %016llx\n", i, c_parr(i, 1), c_parr(i, 0));
    printf("pm %016llx %016llx %d\n", c_pm(1), c_pm(0), c_pmi());
    printf("pb %g mx %g late %g %g\n", (double)c_pb(q), (double)c_mx(pm), (double)c_late(1, 2, 3, 4, 5, 6, 7, q, 0, r),
           (double)c_late(1, 2, 3, 4, 5, 6, 7, q, 1, r));
    printf("va %g %g vap %g %g\n", (double)c_va(3, 1.0L, 2.0L, 3.5L),
           (double)c_va(10, 1.0L, 2.0L, 3.0L, 4.0L, 5.0L, 6.0L, 7.0L, 8.0L, 9.0L, -10.25L),
           (double)c_vap(2, q, r), (double)c_vap(5, q, q, q, q, r));
    printf("cva %g cpb %g\n", (double)c_to_pxx_va(), (double)c_to_pxx_pb());
    return 0;
}
