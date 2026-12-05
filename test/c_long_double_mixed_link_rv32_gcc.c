/* The gcc half of c_long_double_mixed_link_rv32 (built with
   riscv32-esp-elf-gcc -march=rv32imc -mabi=ilp32 -ffreestanding, linked with
   -nostdlib -static against the pxx object). It does no long double
   ARITHMETIC, which would need libgcc's __addtf3 and friends: it moves values,
   picks among them and reads their bytes, so every answer is about where the
   RISC-V psABI puts a binary128 value (by reference, a hidden result pointer
   in a0, by reference through varargs) and what the bytes are. It also holds
   the program's _start: run pxx's main, leave through crtl's exit (which
   flushes stdout).
   bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc */
#include <stdarg.h>
struct P { long double a, b; };
struct M { char c; long double x; int i; };

extern long double pxx_cb(long double a, int i, long double b);
extern long double pxx_va(int n, ...);
extern long double pxx_pb(struct P p, int k, struct P q);
extern long double pg, parr[3];
extern struct M pm;

long double c_pick(int which, long double a, double d, long double b, int k) { (void)d; (void)k; return which ? b : a; }
long double c_nine(long double a, long double b, long double c, long double d, long double e,
                   long double f, long double g, long double h, long double i9)
{ (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; return i9; }
long double c_call(long double x) { return pxx_cb(x, 7, x); }
long double c_field(struct M *m) { return m->x; }
void c_store(struct M *m, long double v) { m->x = v; m->i = 99; }
long double c_glob = 6.5L;
unsigned long long c_word(const void *p, int k) { return ((const unsigned long long *)p)[k]; }
unsigned long long c_bits(long double v, int k) { return c_word(&v, k); }
unsigned long long c_pg(int k) { return c_word(&pg, k); }
unsigned long long c_parr(int i, int k) { return c_word(&parr[i], k); }
unsigned long long c_pm(int k) { return c_word(&pm.x, k); }
int c_pmi(void) { return pm.i; }

long double c_pb(struct P p) { return p.b; }
long double c_late(double a, double b, double c, double d, double e, double f, double g, struct P p, int k, struct P q)
{ (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; return k ? q.a : p.b; }
long double c_mx(struct M m) { return m.i ? m.x : 0; }
long double c_va(int n, ...) { va_list ap; va_start(ap, n); long double r = 0; for (int k = 0; k < n; k++) r = va_arg(ap, long double); va_end(ap); return r; }
long double c_vap(int n, ...) { va_list ap; va_start(ap, n); struct P r = { 0, 0 }; for (int k = 0; k < n; k++) r = va_arg(ap, struct P); va_end(ap); return r.b; }
long double c_to_pxx_va(void) { return pxx_va(10, 1.0L, 2.0L, 3.0L, 4.0L, 5.0L, 6.0L, 7.0L, 8.0L, 9.0L, 10.5L); }
long double c_to_pxx_pb(void) { struct P p = { 1.0L, 2.0L }, q = { 3.0L, 4.0L }; return pxx_pb(p, 1, q); }

extern int main(void);
extern void exit(int);
void _start(void) { exit(main()); }
