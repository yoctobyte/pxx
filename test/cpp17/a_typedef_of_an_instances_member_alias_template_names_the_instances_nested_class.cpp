// A typedef of a class template instance's member alias template
// (nlohmann's `using my_json = json::with_allocator_t<my_allocator>;`)
// names the target instance: its nested class is that instance's, whose
// constructors take the instance's types, not the pattern's.
#include <cstdio>
#include <memory>
#include <string>
#include <type_traits>
template <class T> struct my_alloc : std::allocator<T> {};
template <class S = std::string, template <class> class Al = std::allocator> struct bj {
  using string_t = S;
  template <template <class> class Al2> using with_alloc_t = bj<S, Al2>;
  struct jv {
    int k = 0;
    jv() = default;
    jv(int) : k(1) {}
    jv(const string_t &) : k(2) {}
    jv(string_t &&) : k(3) {}
  };
};
using J = bj<std::wstring>;
using MJ = J::with_alloc_t<my_alloc>;
using D = bj<std::wstring, my_alloc>;
using N = bj<>::with_alloc_t<my_alloc>;
int main() {
  const MJ::string_t v(L"foo");
  const N::string_t n("bar");
  std::printf("%d %d %d\n", MJ::jv(v).k, MJ::jv(MJ::string_t(L"x")).k, MJ::jv(4).k);
  std::printf("%d %d %d\n", (int)std::is_same<MJ::jv, D::jv>::value, (int)std::is_same<MJ, D>::value, (int)std::is_same<MJ::string_t, std::wstring>::value);
  std::printf("%d %d\n", N::jv(n).k, (int)std::is_same<N::jv, bj<std::string, my_alloc>::jv>::value);
  return 0;
}
