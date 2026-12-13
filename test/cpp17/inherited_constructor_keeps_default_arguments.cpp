// A constructor inherited by `using Base::Base;` keeps its default
// arguments: `D d (5)` calls B (int, int = 2). pxx synthesized the
// inherited constructor with plain parameters, so a call that left a
// defaulted one out had no viable constructor: llvm's
// StringMapEntry<std::nullopt_t> (key.size ()) through
// StringMapEntryStorage<std::nullopt_t> (size_t, std::nullopt_t =
// std::nullopt) (StringMapEntry.h:126; FileCollector.cpp, TarWriter.cpp).
#include <new>
#include <optional>
#include <stddef.h>
#include <stdio.h>
#include <utility>
struct B {
  int k;
  explicit B (int a, int b = 2) : k (a + b) {}
};
struct D : B { using B::B; };
struct Base { size_t len; explicit Base (size_t l) : len (l) {} };
template <typename V> struct Storage : Base {
  V second;
  explicit Storage (size_t k) : Base (k), second () {}
  template <typename... I> Storage (size_t k, I &&...iv) : Base (k), second (std::forward<I> (iv)...) {}
  Storage (Storage &) = delete;
};
template <> struct Storage<std::nullopt_t> : Base {
  explicit Storage (size_t k, std::nullopt_t = std::nullopt) : Base (k) {}
  Storage (Storage &) = delete;
};
template <typename V> struct Entry final : Storage<V> {
  using Storage<V>::Storage;
  template <typename... I> static Entry *create (size_t n, I &&...iv) {
    void *p = ::operator new (sizeof (Entry));
    return new (p) Entry (n, std::forward<I> (iv)...);
  }
};
int main () {
  D d (5), e (5, 10);
  Entry<int> *a = Entry<int>::create (3, 7);
  Entry<int> *b = Entry<int>::create (4);
  Entry<std::nullopt_t> *c = Entry<std::nullopt_t>::create (5);
  printf ("%d %d %zu %d %zu %d %zu\n", d.k, e.k, a->len, a->second, b->len, b->second, c->len);
}
