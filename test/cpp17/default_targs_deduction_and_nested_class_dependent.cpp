// 1. P = vec<T> (trailing arguments defaulted) deduces against A =
//    vec<int, va_heap, vl_ptr>: gcc's vec_alloc (vec<T> *&v, ...).
// 2. `typename HT<E>::iterator`, E a class nested in the enclosing class
//    template, depends on the arguments: hash_map::iterator's constructor
//    (it was bound once to the pattern's HT<E>, and no instance matched).
#include <stdio.h>

struct vl_embed {};
struct vl_ptr {};
struct va_heap { typedef vl_ptr default_layout; };
struct va_gc { typedef vl_embed default_layout; };
template <typename T, typename A = va_heap, typename L = typename A::default_layout> struct vec;
template <typename T, typename A> struct vec<T, A, vl_embed> { int k = 1; };
template <typename T> struct vec<T, va_heap, vl_ptr> { int k = 2; };
template <typename T, typename A> void vec_alloc(vec<T, A, vl_embed> *&v, unsigned) { static vec<T, A, vl_embed> s; v = &s; }
template <typename T> void vec_alloc(vec<T> *&v, unsigned) { static vec<T> s; v = &s; }
template <class T, class V> struct summary { vec<T *, V> *m; summary() { vec_alloc(m, 13); } };

template <class T, class A = int> struct V {};
template <class T> int f(V<T> *) { return 1; }
int f(...) { return 2; }

template <class D> struct HT {
  class iterator { public: int *s; iterator() : s(nullptr) {} iterator(int *p) : s(p) {} };
  int x = 4;
  iterator begin() const { return iterator((int *)&x); }
};
template <class K> struct HM {
  struct E { K k; };
  HT<E> m_table;
  class iterator {
  public:
    explicit iterator(const typename HT<E>::iterator &it) : m(it) {}
    int get() { return *m.s; }
  private:
    typename HT<E>::iterator m;
  };
  iterator begin() const { return iterator(m_table.begin()); }
};

int main() {
  summary<int, va_gc> a;
  summary<int, va_heap> b;
  V<int, long> *p = nullptr;
  V<int> *q = nullptr;
  HM<int> h;
  HM<long> h2;
  printf("%d %d %d %d %d %d\n", a.m->k, b.m->k, f(p), f(q), h.begin().get(), h2.begin().get());
  return 0;
}
