// nullptr as an expression in a mangled decltype is LDnE (g++:
// _Z1fI1MEDTcmcldtfp_7emplacefp0_LDnEEcvi_EERT_i). It had no mangling, the
// symbol carried `1?`, and the C stage failed on a stray token (nlohmann's
// json_pointer::object_member_impl, decltype (...emplace_hint (..., key,
// nullptr), ...), in the unit-custom-array-type test).
#include <cstdio>
struct M { int emplace (int, void *p) { return p ? 9 : 1; } };
template <class T> auto f (T &m, int k) -> decltype (m.emplace (k, nullptr), int ()) { return m.emplace (k, nullptr) + 4 + k; }
template <class T> auto g (T *p) -> decltype (p == nullptr) { return p == nullptr; }
int main () { M m; int *q = nullptr; std::printf ("%d %d %d\n", f (m, 2), (int) g (q), (int) g (&m)); }
