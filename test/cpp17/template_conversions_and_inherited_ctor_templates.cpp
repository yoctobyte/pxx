// Conversions through templates, as gcc's sources use them:
// 1. a conversion function template, deduced from the target type
//    (hash_map's reference_pair::operator std::pair<K, V> ());
// 2. __is_convertible between class template instances, through a
//    converting constructor template (default_delete<TW> to
//    default_delete<W>, unique_ptr's constraint);
// 3. an inherited constructor template (`using Base::Base`, gcc
//    libstdc++'s __uniq_ptr_data from __uniq_ptr_impl);
// 4. unique_ptr<Derived> to unique_ptr<Base> passed by value (the
//    text-art widget add_child (make (...))). The constraint's own overload
//    resolution ran in the middle of the outer one's and left it writing
//    through a stale reference into a reallocated array.
#include <stdio.h>
#include <memory>

template <class A, class B> struct pr { A first; B second; pr(A a, B b) : first(a), second(b) {} };
struct reference_pair {
  const int &first;
  long &second;
  reference_pair(const int &k, long &v) : first(k), second(v) {}
  template <class K, class V> operator pr<K, V>() const { return pr<K, V>(first, second); }
};
static long push(const pr<int, long> &p) { return p.first * 100 + p.second; }

struct W { virtual ~W() {} virtual int f() { return 1; } };
struct TW : W { int f() override { return 2; } };
template <class T> struct ee { ee() {} template <class U> ee(const ee<U> &) {} };
struct F { F() {} template <class U> F(const ee<U> &) {} };

struct D { int k = 1; };
template <class T, class Dp> struct impl {
  T *p; int k;
  impl(T *q) : p(q), k(0) {}
  template <class Del> impl(T *q, Del &&d) : p(q), k(d.k + 10) {}
};
template <class T, class Dp> struct data : impl<T, Dp> {
  using impl<T, Dp>::impl;
};

// 5. a member template of an explicit specialization, defined out of line
//    (wi::int_traits <wide_int_storage>::get_binary_precision): `template <>`
//    opened a depth level, so the definition did not match its declaration
namespace wi {
template <class T> struct it;
template <class A, class B> unsigned gbp(const A &, const B &);
template <> struct it<long> { template <class A, class B> static unsigned gbp(const A &, const B &); };
}
template <class A, class B> inline unsigned wi::it<long>::gbp(const A &x, const B &y) { return 100 + x + y; }
template <class A, class B> inline unsigned wi::gbp(const A &x, const B &y) { using rt = wi::it<long>; return rt::gbp(x, y) + 1000; }

static int add(std::unique_ptr<W> c) { return c->f(); }
static std::unique_ptr<TW> make() { return std::unique_ptr<TW>(new TW); }

int main() {
  int k = 3; long v = 9;
  reference_pair r(k, v);
  printf("%ld\n", push(r));
  printf("%d %d %d %d\n", (int)__is_convertible(ee<int>, ee<W>), (int)__is_convertible(ee<int>, F),
         (int)std::is_convertible<std::default_delete<TW>, std::default_delete<W>>::value,
         (int)std::is_convertible<std::unique_ptr<TW>, std::unique_ptr<W>>::value);
  int x = 3; D dd;
  data<int, D> a(&x, dd), b(&x);
  printf("%d %d %d\n", *a.p, a.k, b.k);
  std::unique_ptr<TW> t(new TW);
  printf("%d %d %u\n", add(make()), add(std::move(t)), wi::gbp(3, 1));
  return 0;
}
