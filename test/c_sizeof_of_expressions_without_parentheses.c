/* sizeof before _Generic, a call through (f), a step, a literal with a member */
#include <stdio.h>
struct S { char c[7]; int k; } s, *p = &s;
static struct S f(void) { return s; }
static char g(int x) { return (char)x; }
static struct S *fp(void) { return p; }
static _Bool b;
#define P(...) printf("%d %s\n", (int)sizeof __VA_ARGS__, #__VA_ARGS__)
int main(void)
{
    char *(*pf)(void) = 0; int a[5]; int n = 3;
    P(_Generic(1, int: s)); P(_Generic(1, int: s).c); P(_Generic(1, int: p)->c); P(_Generic(1, int: g)(1));
    P((_Generic(1, int: g)(1))); P(_Generic(1, int: a)[0]); P((g)(1)); P((pf)()); P(*(pf)()); P(f().c); P(fp()->c); P((fp)()->c);
    P((p)->c); P((&s)->c); P(p[0].c); P(*p); P("abc"); P("abc"[1]); P(L"abc"[1]); P("abc" "de"); P("abc" "de"[2]);
    P((struct S){0}); P((struct S){0}.c); P((struct S){ .c = "a" }.k); P((char[]){1, 2, 3}); P((short[]){1, 2, 3}[1]); P((char)); P((a));
    P(!s.k); P(!!b); P(-g(1)); P(~b); P(b); P(+b); P(!a); P(&a); P(*a); P(a[1]); P(__builtin_choose_expr(1, g, f)(1)); P(__builtin_ctz(4)); P(__builtin_ctzll(4));
    P(n++); P(++n); P(a[1]++); P(p->k--); struct { char (*f)(int); } o = { g }; P(o.f(1)); P(o.f); P((n++, b)); P((n ? 1 : 2.0)); P(*"a"); P(&"abc");
    int v[n]; P(v); P(v[0]); P((v)); P(*v); printf("%d\n", n);
    return 0;
}
