// A chain of member templates of a concrete specialization,
// TO<C1, short>::FS<short>::with_counts<3>::type, written directly or through
// an alias template (`using FixedSizeStorage = TO<C1, short>::FS<Ty...>;`), is
// a type in sizeof (...). The qualifier went dependent at FS<short>, so
// with_counts< read as a less-than ("`with_counts` is a template, not a
// value"), and the alias's target was no template-id, so its members were
// not found (llvm's TrailingObjects FixedSizeStorage, TrailingObjectsTest).
#include <cstdio>
#include <cstddef>
template <class Base, class... Ts> struct TO {
  static constexpr size_t total(size_t c) { return sizeof(Base) + c * 2; }
  template <class... Tys> struct FS {
    template <size_t... Counts> struct with_counts {
      static constexpr size_t Size = total(Counts...);
      struct type { alignas(Base) char buffer[Size]; };
    };
  };
};
class C1 : TO<C1, short> {
  friend TO;
  unsigned n;
public:
  template <class... Ty> using FixedSizeStorage = TO<C1, short>::FS<Ty...>;
};
int main() {
  std::printf("%zu %zu %zu %zu\n", sizeof(C1::FixedSizeStorage<short>::with_counts<3>::type),
              alignof(C1::FixedSizeStorage<short>::with_counts<1>::type),
              sizeof(TO<int, short>::FS<short>::with_counts<3>::type),
              sizeof(TO<double, short>::FS<char>::with_counts<1>));
}
