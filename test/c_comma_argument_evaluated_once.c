/* A call argument with a comma somewhere inside it, and calls around the comma:
   everything in it runs once. */
#include <stdio.h>
struct B { int h; char c; unsigned short u; float f; double d; int a[3]; struct B *next; };
static int n;
static struct B g;
static struct B *add(struct B *b, int v) { n++; b->h += v; b->c -= v; b->u -= v; b->f += v; b->d += v; b->a[1] += v; b->next = b; return b; }
static struct B *id(struct B *b) { return b; }
static int rd(const int *p) { return *p; }
static int rd2(const int *p, const int *q) { return *p + *q; }
static int vi(int v) { return v; }
static long long vl(long long v) { return v; }
static double vd(double v) { return v; }
static float vf(float v) { return v; }
static int vc(char v) { return v; }
static unsigned vu(unsigned short v) { return v; }
static int any(int k, ...) { return k; }
#define T(fmt, e) do { n = 0; g = (struct B){0}; printf(fmt " ", e); printf("calls %d h %d\n", n, g.h); } while (0)
int main(void) {
  int t2 = 0, t5 = 0;
  T("%d", rd(&((*id((struct B *)(&(*add(&g, (t2 = 3, t2)))))).h)));
  T("%d", rd2(&((*id(add(&g, (t2 = 3, t2)))).h), (t5 = 3, &t5)));
  T("%d", rd(&id(add(&g, (t2 = 3, 3)))->h));
  T("%d", rd(&id(add(&g, (t2 = 3, 3)))->a[1]));
  T("%d", rd(id(add(&g, (t2 = 3, 3)))->a + 1));
  T("%d", vi(id(add(&g, (t2 = 3, 3)))->c));
  T("%lld", vl(id(add(&g, (t2 = 3, 3)))->u));
  T("%d", vc(id(add(&g, (t2 = 300, t2)))->h));
  T("%u", vu(id(add(&g, (t2 = -3, t2)))->h));
  T("%.1f", vd(id(add(&g, (t2 = 3, 3)))->f));
  T("%.1f", vd(id(add(&g, (t2 = 3, 3)))->h));
  T("%.1f", vf(id(add(&g, (t2 = 3, 3)))->d));
  T("%d", vi(id(add(&g, (t2 = 3, 3)))->d));
  T("%d", vi(!id(add(&g, (t2 = 3, 3)))));
  T("%d", rd(&id(id(add(&g, (t2 = 3, 3)))->next)->h));
  T("%d", any(1, id(add(&g, (t2 = 3, 3)))->f, &id(add(&g, (t2 = 1, 1)))->h));
  T("%.1f", id(add(&g, (t2 = 3, 3)))->f);
  T("%d", *&id(add(&g, (t2 = 3, 3)))->h);
  return 0;
}
