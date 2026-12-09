// A template template parameter used as a qualifier, gcc's hash_table:
// `template<typename Type> class Allocator = xcallocator` and
// `Allocator <value_type>::data_alloc (n)`. The template-id kept naming
// the parameter after substitution ("a dependent name outside a template
// instantiation"), and the parameter's default was never taken.
#include <stdio.h>
#include <stdlib.h>

template <typename Type> struct xcallocator {
  static Type *data_alloc(size_t c) { return (Type *)calloc(c, sizeof(Type)); }
};
template <typename Type> struct tagged {
  static Type *data_alloc(size_t c) { Type *p = (Type *)calloc(c, sizeof(Type)); p[0] = 40; return p; }
};

template <typename D, template <typename Type> class Allocator = xcallocator>
struct hash_table {
  typedef typename D::value_type value_type;
  value_type *alloc_entries(size_t n) const;
  value_type *inline_alloc(size_t n) const { return Allocator<value_type>::data_alloc(n); }
};

template <typename D, template <typename Type> class Allocator>
inline typename hash_table<D, Allocator>::value_type *
hash_table<D, Allocator>::alloc_entries(size_t n) const {
  value_type *nentries;
  nentries = Allocator <value_type> ::data_alloc(n);
  return nentries;
}

struct Desc { typedef int value_type; };

int main() {
  hash_table<Desc> h;
  hash_table<Desc, tagged> t;
  int *a = h.alloc_entries(4), *b = h.inline_alloc(2), *c = t.alloc_entries(3);
  a[3] = 7; b[1] = 2;
  printf("%d %d %d %d\n", a[3], a[0], b[1], c[0] + 2);
  free(a); free(b); free(c);
  return 0;
}
