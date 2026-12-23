// A nested type named through a member typedef of a concrete
// specialization, where the pattern declares it through a template template
// parameter: `F::object_t::iterator` with F = basic<fmap> and object_t =
// OT<int, int>. pxx took it for a value in a template argument list
// (nlohmann json's with_object_t<forward_only_map>, unit-custom-object-type:
// "the value of argument 1 of template iterator_traits is not a constant").
#include <cstdio>
#include <iterator>
#include <map>
#include <type_traits>
template <class K, class V, class... R> struct fmap : std::map<K, V> {
  struct it { using iterator_category = std::forward_iterator_tag; using value_type = int; using difference_type = long; using pointer = int *; using reference = int &; };
  using iterator = it;
};
template <template <class, class, class...> class OT = std::map> struct basic {
  using object_t = OT<int, int>;
  template <template <class, class, class...> class OT2> using with_object_t = basic<OT2>;
};
using J = basic<>;
using F = J::with_object_t<fmap>;
int main () {
  std::printf ("%d\n", (int) std::is_same<std::iterator_traits<F::object_t::iterator>::iterator_category, std::forward_iterator_tag>::value);
  std::printf ("%d\n", (int) std::is_same<F::object_t::iterator, fmap<int, int>::it>::value);
  return 0;
}
