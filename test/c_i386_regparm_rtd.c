/* -mregparm=3 -mrtd on i386 (GRUB i386-pc builds all its C so), the pxx side.
   tools/check_i386_regparm.sh compiles it with pxx and
   test/c_i386_regparm_rtd_main.c with gcc, both -m32 -mregparm=3 -mrtd, and
   links them: every call below crosses the compilers, both ways. */
/* va_list at file scope first: bug-c-builtin-va-list-first-named-inside-a-function-body-pulls-stdarg-h-into-the-body */
typedef __builtin_va_list va_list;
struct pair { int a, b; };
int gcc_side(int a, int b, int c, int d);
int add3(int a, int b, int c) { return a * 100 + b * 10 + c; }
long long mix(int a, long long b, int c, int d) { return a + b * 2 + c * 3 + d * 4; }
int five(int a, int b, int c, int d, int e) { return a - b + c - d + e * 7; }
int pairarg(struct pair s, int z) { return s.a * s.b + z; }
double scale(int y, double x) { return x * y; }
int __attribute__((regparm(0))) r0(int a, int b) { return a - b; }
int __attribute__((cdecl)) cd(int a, int b, int c, int d) { return a * b - c * d; }
int __attribute__((stdcall, regparm(1))) sc(int a, int b, int c) { return a * 7 + b * 5 + c; }
int sumv(int n, ...)
{
  va_list ap;
  int s = 0, i;
  __builtin_va_start(ap, n);
  for (i = 0; i < n; i++) s += __builtin_va_arg(ap, int);
  __builtin_va_end(ap);
  return s;
}
int call_back(int (*f)(int, int, int), int x) { return f(x, x + 1, x + 2) + 1; }
int call_gcc(int x) { return gcc_side(x, 2, 3, 4) + sumv(3, 1, 2, 3) + r0(9, 4) + sc(1, 2, 3); }
int (*get_add3(void))(int, int, int) { return add3; }
/* struct results under -freg-struct-return: 4 and 8 bytes in registers, 12
   through a hidden pointer (in eax under regparm); called from gcc, and pxx
   calling gcc's, directly and through a pointer */
struct rgba { unsigned char r, g, b, a; };
struct two { int x, y; };
struct three { int x, y, z; };
struct rgba mkrgba(int r, int g) { struct rgba c; c.r = r; c.g = g; c.b = 3; c.a = 4; return c; }
struct two mktwo(int a, int b) { struct two t; t.x = a * 2; t.y = b * 3; return t; }
struct three mkthree(int a, int b, int c) { struct three t; t.x = a; t.y = b + 1; t.z = c + 2; return t; }
struct three gcc_three(int a);
struct two gcc_two(int a);
int use_structs(int a)
{
  struct three (*fp)(int, int, int) = mkthree;
  struct three t = gcc_three(a), u = fp(a, a, a);
  struct two w = gcc_two(a);
  struct rgba c = mkrgba(a, a + 1);
  return t.x + t.y * 10 + t.z * 100 + u.z * 1000 + w.x * 10000 + w.y * 100000 + c.g * 1000000;
}
