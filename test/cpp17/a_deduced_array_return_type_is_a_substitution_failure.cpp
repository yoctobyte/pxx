// V pick (const char *, const V &) with V = char[4] from "bar" returns an
// array: a deduction failure ([temp.deduct]/11), so the V && overload is
// chosen (nlohmann/json value ("key", "default")).
#include <cstdio>
#include <string>
template <class V> V pick(const char *, const V &d) { return d; }
template <class V> std::string pick(const char *, V &&d) { return std::string("rv:") + d; }
template <class V> V twice(V v) { return v; }
template <class F> int call(F) { return 1; }
template <class F> auto call2(F *f) -> decltype(f()) { return f(); }
int main() {
  std::printf("%s\n", pick("k", "bar").c_str());
  const char *p = twice("ab");
  std::printf("%s\n", p);
}
