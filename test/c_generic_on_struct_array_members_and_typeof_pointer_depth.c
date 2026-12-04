/* systemd's const_generic -- _Generic(0 ? (p) : (void *) 1, const void *: ..,
   void *: ..) -- over three shapes pxx could not type:
   - an array member whose elements are structs (a flexible one too), and the
     const of the object it is reached through (`const P *pp; pp->pol`);
   - `&pp->n` through a pointer to const;
   - typeof of a pointer two levels deep, of a call returning one, and of
     `*call`: STRV_FOREACH's `for (typeof(*(strv_skip(l, 1))) *s, ...)`. */
#include <stdio.h>
#define K(x) _Generic(0 ? (x) : (void*) 1, const void*: 1, void*: 2)
#define T(x) _Generic((x), char*: 1, char**: 2, const char*: 3, char***: 4, default: 9)
#define AP(e) ({ typeof(e) _e = (e); _e; })
typedef struct PP { int d; } PP;
typedef struct P { int n; int x[2]; PP pol[]; } P;
struct S { int n; int a[2]; struct { int in[2]; } sub; };
static char *v[] = {"a", "b", 0};
static char **skip(char **l, int n) { return l + n; }
static char *one(char **l) { return *l; }
int main(void) {
  const P *pp = 0; P *mp = 0; const struct S cs = {0}; const struct S *csp = &cs; struct S ms = {0};
  printf("%d %d %d %d %d %d %d %d %d %d\n", K(AP(pp)->pol), K(pp->pol), K(AP(mp)->pol), K(mp->pol),
         K(pp->x), K(cs.a), K(csp->a), K(&pp->n), K(ms.a), K(cs.sub.in));
  char **l = v; int c = 0;
  typeof(l) a = 0; typeof(skip(l, 1)) b = 0; typeof(one(l)) cc = 0; typeof(l + 1) d = 0; typeof(l) *e = 0;
  typeof(*(skip(l, 1))) f = 0; typeof(*(skip(l, 1))) *g = 0;
  printf("%d %d %d %d %d %d %d %d\n", T(a), T(b), T(cc), T(d), T(e), T(f), T(g), T(*g));
  for (typeof(*(skip(l, 1))) *s, *i = skip(l, 1); (s = i) && *i; i++) c += K(*i);
  for (typeof(*(l)) *s, *i = l; (s = i) && *i; i++) c += 10 * K(*i);
  printf("%d %s\n", c, *skip(l, 1));
  return 0;
}
