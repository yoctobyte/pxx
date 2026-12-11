// equal to g++: a range-for over a non-class, non-array range finds begin/end by
// argument-dependent lookup alone ([stmt.ranged]/1.3). In a member of a class with its
// own begin (gcc cp/module.cc's depset::hash, a hash_table, over a vec<T, va_gc> *),
// ordinary lookup found the member: no viable function for a call to begin.
#include <stdio.h>
struct vl_embed {};
struct vl_ptr {};
struct va_heap { typedef vl_ptr default_layout; };
struct va_gc { typedef vl_embed default_layout; };
template <typename T, typename A = va_heap, typename L = typename A::default_layout> struct vec;
template <typename T, typename A> struct vec<T, A, vl_embed> {
  unsigned n; T d[4];
  T *begin () { return d; } T *end () { return d + n; }
};
template <typename T, typename A, typename L> T *begin (vec<T, A, L> *v) { return v ? v->begin () : nullptr; }
template <typename T, typename A, typename L> T *end (vec<T, A, L> *v) { return v ? v->end () : nullptr; }
struct elt { int value; };
struct node { vec<elt, va_gc> *elts; };
#define ELTS(N) ((N)->elts)
struct table { int *begin () { return 0; } int *end () { return 0; } };
struct hash : table {
  int sum (node *n) { int s = 0; for (auto &f : ELTS (n)) s += f.value; return s; }
};
int main () {
  vec<elt, va_gc> v; v.n = 3; v.d[0].value = 1; v.d[1].value = 2; v.d[2].value = 4;
  node nd { &v }, empty { nullptr };
  int s = 0;
  for (auto &f : ELTS (&nd)) s += f.value;
  for (auto &f : ELTS (&empty)) s += 100 + f.value;
  hash h;
  printf ("%d %d %d\n", s, h.sum (&nd), h.sum (&empty));
  return 0;
}
