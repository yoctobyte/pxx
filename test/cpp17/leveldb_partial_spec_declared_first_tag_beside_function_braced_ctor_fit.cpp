// Shapes from leveldb (and its googletest 1.15):
//  - a partial specialization declared first and defined later is the one
//    matching finds: libstdc++ 15's bits/atomic_base.h declares
//    `template<typename _Tp> struct atomic<_Tp*>;`, so every std::atomic<T*>
//    was an unresolved type (skiplist.h's std::atomic<Node*> next_[1]);
//  - `struct ::stat` and `::stat (...)` beside each other: the tag through
//    a qualifier, and the function hides it in an expression (env_posix.cc);
//  - `FlatTuple::FlatTupleBase (...)` as the mem-initializer of a
//    constructor template;
//  - a braced argument fits a class only if one of its constructors takes
//    it: set<pair<int, int>>::insert ({1, 2}) was ambiguous with
//    insert (node_type&&).
#include <atomic>
#include <set>
#include <map>
#include <utility>
#include <stdio.h>
#include <sys/stat.h>
template <typename T> struct XB;
template <typename T> struct XB<T *>;
template <typename T> struct XB { T i; int load () const { return 1; } };
template <typename T> struct XB<T *> { T *p; XB (T *q) : p (q) {} T *load () const { return p; } };
struct Tag {};
template <class D, class I> struct FB;
template <class D, size_t... I> struct FB<D, std::index_sequence<I...>> {
  FB () = default;
  template <class... A> explicit FB (Tag, A &&...) : n (sizeof... (A)) {}
  int Get () const { return n; }
  int n = 0;
};
template <class... T> struct FT : private FB<FT<T...>, std::make_index_sequence<sizeof... (T)>> {
  FT () = default;
  template <class... A> explicit FT (Tag t, A &&...a) : FT::FB (t, std::forward<A> (a)...) {}
  using FT::FB::Get;
};
struct P { int a, b; P (int x, int y) : a (x), b (y) {} };
struct A {};
struct NH { NH () {} private: NH (P *, const A &) {} };
struct S { int f (const P &) { return 1; } int f (P &&) { return 2; } int f (NH &&) { return 3; } };
template <typename K> struct SL {
  struct Node {
    K key;
    Node *Next (int n) { return next_[n].load (std::memory_order_acquire); }
    void SetNext (int n, Node *x) { next_[n].store (x, std::memory_order_release); }
    std::atomic<Node *> next_[1];
  };
};
int main () {
  long v[2] = {5, 6};
  XB<long *> xb (v);
  std::atomic<long *> a (v);
  a.fetch_add (1);
  SL<int>::Node n1 {}, n2 {};
  n2.key = 9;
  n1.SetNext (0, &n2);
  printf ("%zu %ld %zu %ld %d\n", sizeof (xb), *xb.load (), sizeof (a), *a.load (), n1.Next (0)->key);
  struct ::stat st;
  int r = ::stat ("/", &st);
  FT<int, char> ft (Tag (), 1, 'c');
  S s;
  std::set<std::pair<int, int>> sp; sp.insert ({1, 2}); sp.insert ({1, 2}); sp.insert ({3, 4});
  std::map<int, int> m; m.insert ({7, 8});
  printf ("%d %d %d %d %zu %d\n", r, S_ISDIR (st.st_mode) ? 1 : 0, ft.Get (), s.f ({1, 2}), sp.size (), m[7]);
}
