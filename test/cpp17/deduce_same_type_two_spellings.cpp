// A template parameter deduced twice as the same type spelled two ways: from
// a class instance's argument, the written `vec<tree, va_gc> *` (a
// specialization not instantiated yet), and from another argument, the
// pointer to its instance. Deduction compares them resolved (gcc
// c-common.cc `vec_safe_push (tree_vector_cache, vec)`: no viable function).
#include <stdio.h>
struct vl_embed {}; struct vl_ptr {};
struct va_heap { typedef vl_ptr default_layout; }; struct va_gc { typedef vl_embed default_layout; };
template <typename T, typename A = va_heap, typename L = typename A::default_layout> struct vec;
template <typename T, typename A> struct vec<T, A, vl_embed> { T d[8]; unsigned n; T *quick_push (const T &o) { d[n] = o; return &d[n++]; } };
template <typename T, typename A> inline T *vec_safe_push (vec<T, A, vl_embed> *&v, const T &obj) { return v->quick_push (obj); }
typedef int *tree;
typedef vec<tree, va_gc> *tree_gc_vec;
static vec<tree_gc_vec, va_gc> *cache;
void release (vec<tree, va_gc> *vec) { vec_safe_push (cache, vec); }
int main () { static vec<tree_gc_vec, va_gc> c = {}; static vec<tree, va_gc> v = {}, w = {}; cache = &c; release (&v); tree_gc_vec t = &w; vec_safe_push (cache, t); printf ("%u %d %d\n", c.n, c.d[0] == &v, c.d[1] == &w); }
