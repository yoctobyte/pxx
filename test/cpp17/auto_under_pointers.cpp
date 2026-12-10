// auto under more than one pointer declarator deduces from the initializer
// level by level, keeping the cv written at each level (gcc rtl-ssa
// `auto **base = static_cast<access_info **> (obstack_finish (m_obstack));`
// then `return { base, num_accesses };` to an array_slice).
#include <stdio.h>
int g = 5; int *gp = &g; int **mk () { return &gp; } const int *ck () { return &g; }
int main1 () { auto **p = mk (); auto *q = mk (); const auto *r = ck (); auto *const s = gp; const auto **t = (const int **) mk (); printf ("%d %d %d %d %d\n", **p, **q, *r, *s, **t); return 0; }
template <typename T> class sl { public: using iterator = T *; sl () : b (nullptr), n (0) {} sl (iterator b, unsigned int n) : b (b), n (n) {} template <unsigned long N> sl (T (&a)[N]) : b (a), n (N) {} T *b; unsigned n; };
struct ai { int k; };
void *fin (void *p) { return p; }
sl<ai *> f1 (unsigned n, void *mem) { if (n == 0) return {}; auto **base = static_cast<ai **> (fin (mem)); return { base, n }; }
sl<ai *> f2 (unsigned n, void *mem) { ai **base = static_cast<ai **> (fin (mem)); return { base, n }; }
void main2 () { ai x{3}; ai *arr[1] = {&x}; sl<ai *> s = f1 (1, arr); sl<ai *> t = f2 (1, arr); printf ("%d %d %u\n", s.b[0]->k, t.b[0]->k, s.n); }
int main () { main1 (); main2 (); }
