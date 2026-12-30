/* Output as gcc. bug-c-typeof-of-the-address-of-a-pointer-loses-its-depth */
#include <stdio.h>
typedef struct pt { int x, y; struct pt *n; } pt; typedef pt *PP; static int ga[5] = { 1, 2, 3, 4, 5 }; static int tw(int x) { return 2 * x; }
struct H { pt *a[2]; int **q; PP z; char *s; void *v; int (*f)(int); };
#define SWAP(a, b) do { typeof(&(a)) x_ = &(a), y_ = &(b); typeof(a) t_ = *x_; *x_ = *y_; *y_ = t_; } while (0)
#define KIND(e) _Generic((e), int **: 1, char **: 2, pt **: 3, void **: 4, int ***: 5, default: 9)
int main(void) { pt u = { 1, 2 }, w = { 3, 4, &u }; int *p = ga, *r = ga + 1, **pp = &p; char *s = "abc", *t = "xyz"; struct H h = { { &u, &w }, pp, &w, s, ga, tw }, *hp = &h; void *v = ga; int (*f)(int) = tw; int *ar[2] = { ga, ga + 2 }; const char *cs = "k";
 SWAP(p, r); printf("%d %d\n", *p, *r); SWAP(s, t); printf("%s %s\n", s, t); SWAP(h.a[0], h.a[1]); printf("%d %d\n", h.a[0]->x, h.a[1]->x); typeof(&h.z) z = &h.z; printf("%d %d\n", (*z)->n->y, (*z)[0].y); typeof(&hp->q) q = &hp->q; printf("%d\n", (**q)[1]);
 typeof(&v) vv = &v; printf("%d %d\n", *(int *)*vv, (int)sizeof *vv); typeof(&ar[1]) a1 = &ar[1]; printf("%d %d\n", (*a1)[1], a1[-1][0]);
 typeof(&cs) c = &cs; *c = "mn"; printf("%s %c\n", cs, (*c)[1]); typeof(*&p) d = ga; printf("%d\n", d[1]); typeof(&pp) p3 = &pp; printf("%d\n", ***p3); typeof(&u.n) un = &w.n; printf("%d\n", (*un)->y); typeof(&*p) e = p; printf("%d\n", e[1]); typeof(&ga[1]) g = &ga[1]; printf("%d\n", g[1]);
 __auto_type at = &p; printf("%d\n", (*at)[1]); printf("%d %d %d\n", KIND((typeof(&p))0), KIND((typeof(&s))0), KIND((typeof(&h.z))0)); printf("%d %d\n", __builtin_types_compatible_p(typeof(&p), int **), __builtin_types_compatible_p(typeof(&p), int *)); for (typeof(&ar[0]) it = ar; it < ar + 2; it++) printf("%d ", **it); puts(""); }
