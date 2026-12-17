// __PRETTY_FUNCTION__ as g++ spells it: return type, qualified name,
// parameters, and `[with P = arg; ...]` for a template instance. llvm's
// getTypeName<T> () reads T out of the `[with ...]` part; pxx gave the
// bare function name and substr (npos) threw.
#include <cstdio>
#include <cstring>
#include <string_view>
namespace ns {
struct S {};
template <class D> const char *name() { return __PRETTY_FUNCTION__; }
template <class A, int N> struct C { static const char *m() { return __PRETTY_FUNCTION__; } const char *k(long, unsigned) const { return __PRETTY_FUNCTION__; } };
}
namespace tn {
template <typename DesiredTypeName> std::basic_string_view<char> getTypeName() {
  std::string_view Name = __PRETTY_FUNCTION__;
  std::string_view Key = "DesiredTypeName = ";
  std::string_view Start = Name.substr(Name.find(Key));
  std::string_view Sub = Start.substr(Key.size());
  return Sub.substr(0, Sub.size() - 1);
}
}
namespace { namespace N1 { struct S1 {}; class C1 {}; union U1 {}; } }
int f(int, double) { std::puts(__PRETTY_FUNCTION__); std::puts(__FUNCTION__); return 0; }
static void g(const char *, char **, short) { std::puts(__PRETTY_FUNCTION__); }
int main() {
  std::puts(ns::name<int>()); std::puts(ns::name<ns::S>()); std::puts(ns::name<const unsigned long *>());
  std::puts(ns::C<char, 3>::m()); std::puts(ns::C<short, -1>().k(1, 2));
  std::string_view a = tn::getTypeName<N1::S1>(), b = tn::getTypeName<N1::C1>(), c = tn::getTypeName<N1::U1>();
  std::printf("%.*s\n%.*s\n%.*s\n", (int)a.size(), a.data(), (int)b.size(), b.data(), (int)c.size(), c.data());
  std::string_view i = tn::getTypeName<int>(), l = tn::getTypeName<long long>();
  std::printf("%.*s %.*s\n", (int)i.size(), i.data(), (int)l.size(), l.data());
  g("", nullptr, 0);
  return f(1, 2);
}
