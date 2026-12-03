/* The pxx half of the i386 struct-result row: compiled by pxx --target=i386
   --emit-obj, linked into a gcc -m32 main (c_struct_result_cross_i386_main.c).
   i386 SysV passes a struct result's destination as a hidden FIRST stack
   argument that the callee pops; pxx passed it in ecx.
   bug-c-i386-a-struct-result-uses-ecx-where-gcc-m32-passes-a-hidden-stack-pointer */
struct r3 { char c; double v; int i; };
struct r2 { int a, b; };
extern struct r3 g_mk(double v, int i);
struct r3 p_mk(double v, int i) { struct r3 r = { 'p', v, i }; return r; }
struct r2 p_pair(int a, int b) { struct r2 r = { a, b }; return r; }
static struct r3 p_local(int i) { struct r3 r = { 'l', 0.25, i }; return r; }
/* pxx calls gcc's struct-returning function, directly and through a pointer */
int p_relay(int i)
{
    struct r3 (*fp)(int) = p_local;
    struct r3 a = g_mk(1.5, i), b = fp(i + 1);
    return a.c + (int)(a.v * 10) + a.i * 100 + b.c + b.i * 1000;
}
