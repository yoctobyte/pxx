// A partial specialization's arguments are the class template's, not part
// of the function body being instantiated when the class is instantiated.
// llvm's is_bitmask_enum<E> tests sizeof (E::LLVM_BITMASK_LARGEST_ENUMERATOR);
// reached from decltype (&P::Get (m)) in a googletest MatcherBase member
// template, through llvm's operator& template's default argument, the
// sizeof was typed by the body's maps and E::LARGEST "was not declared"
// instead of the specialization not matching (llvm's BitmaskEnumTest).
#include <type_traits>
#include <cstdio>
namespace llvm {
template <typename E, typename Enable = void> struct is_bm : std::false_type {};
template <typename E> struct is_bm<E, std::enable_if_t<sizeof (E::LARGEST) >= 0>> : std::true_type {};
namespace D {
template <typename E, typename = std::enable_if_t<is_bm<E>::value>>
constexpr E operator& (E a, E b) { return E (int (a) & int (b)); }
}
}
using ::llvm::D::operator&;
enum class F { A = 1, B = 3, LARGEST = B };
template <typename T> struct MI { virtual bool f (T x) const = 0; };
template <typename T> struct MIx : MI<T> { bool f (T) const override { return true; } };
template <typename T> struct MB {
  int x;
  template <typename P> static const MB *g (const MB &m) { return &m; }
  const MB *h () const { return g<int> (*this); }
  template <typename P> static const void *gd (const MB &m) {
    return std::is_convertible<decltype (&P::Get (m)), const void *>::value ? (const void *) &m : (const void *) &P::Get (m);
  }
  template <typename U> struct Pol { static const MI<U> &Get (const MB &) { static MIx<U> k; return k; } };
  const void *dd () const { return gd<Pol<const T &>> (*this); }
};
struct Q { int v; };
int main () {
  MB<int> m {5};
  Q q {1};
  std::printf ("%d %d %d %d %d\n", m.h ()->x + (m.dd () != nullptr), (&q)->v, (int) (F::B & F::A),
               (int) llvm::is_bm<MI<int>>::value, (int) llvm::is_bm<F>::value);
}
