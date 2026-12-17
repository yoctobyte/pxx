// A member alias template of a class template's instance, given as a
// template template argument (`B<object_for<std::string>::type>`), names the
// instance's member. The pattern's was bound, its K unbound, and
// ObjectType<S, int, ...> in B stayed std::map<K, ...>, no class: "member
// access on a non-class" (nlohmann's json::with_object_t<object_for<
// key_full>::type>, the unit-custom-key-type tests; frank's toy).
#include <cstdio>
#include <map>
#include <memory>
#include <string>
template <template <class, class, class, class> class ObjectType, class S = std::string>
struct B {
  using object_t = ObjectType<S, int, std::less<>, std::allocator<std::pair<const S, int>>>;
  object_t *obj;
  B() : obj(new object_t) {}
  ~B() { delete obj; }
  std::size_t add(const char *k, int v) { (*obj)[k] = v; return obj->size(); }
  template <template <class, class, class, class> class O2> using with_object_t = B<O2, S>;
};
template <class K> struct object_for {
  template <class Key, class Value, class Compare, class Allocator>
  using pair_allocator = typename std::allocator_traits<Allocator>::template rebind_alloc<std::pair<const K, Value>>;
  template <class Key, class Value, class Compare, class Allocator>
  using type = std::map<K, Value, std::less<K>, pair_allocator<Key, Value, Compare, Allocator>>;
};
template <class K, class V, class C, class A> using plain_map = std::map<K, V, std::less<K>, A>;
template <class A, class Bt> struct P { int v = sizeof (A) * 10 + sizeof (Bt); };
template <template <class, class> class O> struct H { using t = O<char, int>; int g () { t x; return x.v; } };
template <class K> struct of { template <class X, class Y> using type = P<K, Y>; };
using J0 = B<std::map>;
using J1 = B<plain_map>;
using J2 = B<object_for<std::string>::type>;
using J3 = J0::with_object_t<object_for<std::string>::type>;
int main() {
  J0 a; J1 b; J2 c; J3 d;
  H<of<double>::type> h;
  std::printf ("%d\n", h.g ());
  std::printf("%zu %zu %zu %zu\n", a.add("x", 1), b.add("x", 1) + b.add("y", 2), c.add("z", 3), d.add("w", 4));
}
