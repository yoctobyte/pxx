/* the gcc side of tools/check_i386_regparm.sh (see c_i386_regparm_rtd.c).
   libc is not built -mregparm: printf is declared plain cdecl. */
__attribute__((regparm(0), cdecl)) int printf(const char *, ...);
struct pair { int a, b; };
int add3(int a, int b, int c);
long long mix(int a, long long b, int c, int d);
int five(int a, int b, int c, int d, int e);
int pairarg(struct pair s, int z);
double scale(int y, double x);
int __attribute__((regparm(0))) r0(int a, int b);
int __attribute__((cdecl)) cd(int a, int b, int c, int d);
int __attribute__((stdcall, regparm(1))) sc(int a, int b, int c);
int sumv(int n, ...);
int call_back(int (*f)(int, int, int), int x);
int call_gcc(int x);
int (*get_add3(void))(int, int, int);
struct rgba { unsigned char r, g, b, a; };
struct two { int x, y; };
struct three { int x, y, z; };
struct rgba mkrgba(int r, int g);
struct two mktwo(int a, int b);
struct three mkthree(int a, int b, int c);
int use_structs(int a);
struct three gcc_three(int a) { struct three t; t.x = a; t.y = a + 2; t.z = a + 4; return t; }
struct two gcc_two(int a) { struct two t; t.x = a + 1; t.y = a - 1; return t; }
int gcc_side(int a, int b, int c, int d) { return a * 1000 + b * 100 + c * 10 + d; }
static int cb(int a, int b, int c) { return a + b * c; }
int main(void)
{
  struct pair p = { 6, 7 };
  printf("%d %lld %d %d %d\n", add3(1, 2, 3), mix(1, 10000000000LL, 3, 4), five(1, 2, 3, 4, 5),
         pairarg(p, 8), (int)scale(3, 2.5));
  printf("%d %d %d %d\n", r0(10, 3), cd(5, 6, 2, 3), sc(1, 2, 3), sumv(4, 10, 20, 30, 40));
  printf("%d %d %d\n", call_back(cb, 2), call_gcc(5), get_add3()(4, 5, 6));
  {
    struct rgba c = mkrgba(9, 8);
    struct two t = mktwo(5, 6);
    struct three h = mkthree(1, 2, 3);
    printf("%d %d %d %d %d %d %d %d %d\n", c.r, c.g, c.b, c.a, t.x, t.y, h.x, h.y, h.z);
  }
  printf("%d\n", use_structs(2));
  return 0;
}
