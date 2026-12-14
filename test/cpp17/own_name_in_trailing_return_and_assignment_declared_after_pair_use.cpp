// two lookups nlohmann/json's basic_json needs:
//  - a function template's trailing return naming its own name finds the
//    overloads around it, not only itself (nlohmann's `input_adapter
//    (T (&)[N]) -> decltype (input_adapter (array, array + N))`: the
//    substitution failed and json::parse ("...") silently took the
//    pointer overload)
//  - a class template whose member mentions std::pair<int, J> before its
//    operator= (J) is declared: the pair, instantiated while J's members
//    were cloned, asked whether J is copy-assignable, and pxx remembered
//    an implicit copy assignment too, so `j = nullptr` was ambiguous
extern "C" int printf (const char *, ...);
#include <cstddef>
#include <utility>
int f (double, double) { return 4; }
template <typename T> long f (T) { return 1; }
template <typename T, unsigned long N> auto f (T (&)[N]) -> decltype (f (1.0, 2.0)) { return 2; }
template <typename T> struct J {
  int v = 0;
  J () = default;
  J (int x) : v (x) {}
  J (std::nullptr_t) : v (-1) {}
  int key (std::pair<int, J> const &p) const { return p.first + p.second.v; }
  J &operator= (J o) noexcept { v = o.v + 100; return *this; }
};
int main () {
  printf ("%d %d\n", (int) f ("abc"), (int) sizeof (f ("abc")));
  J<int> j; j = nullptr;
  printf ("%d\n", j.v);
  J<int> k (5); j = k;
  printf ("%d %d\n", j.v, j.key ({7, k}));
  return 0;
}
