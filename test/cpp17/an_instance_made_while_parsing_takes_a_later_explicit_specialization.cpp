// An instance made while the unit is still being parsed (naming Base inside
// Derived makes the parser instantiate Sized<int, HolderSize>, whose value
// argument takes sizeof (Holder), which completes Map<Key, int>'s arguments
// and made Info<Key> from the empty primary) takes the explicit
// specialization declared after it. Nothing looked Info<Key> up again, so
// find () saw no isEqual (clang ASTContext.cpp, DenseMapInfo<FoldingSetNodeID>).
#include <cstdio>
template <class T, class = void> struct Info {};
template <class K, class V, class KI = Info<K>> struct Map {
  K k;
  V v;
  KI info() const { return KI(); }
  int find() const { return KI::isEqual(k, k) ? 1 : 0; }
};
struct Key { int v; };
struct Holder { Map<Key, int> m; };
enum { HolderSize = sizeof(Holder) };
template <class T> struct Base { T t; };
template <class T, int N> struct Sized : Base<T> { char buf[N]; };
struct Derived : Sized<int, HolderSize> { Base<int> *self; };
template <> struct Info<Key> {
  static bool isEqual(const Key &a, const Key &b) { return a.v == b.v; }
};
int main() {
  Holder h;
  h.m.k.v = 1;
  Derived d;
  std::printf("%d %d\n", h.m.find(), (int)sizeof(d.buf));
}
