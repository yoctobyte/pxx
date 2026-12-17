#include <cstdio>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>
#include <type_traits>
struct J;
template <typename B> struct Ref {
  B owned; const B *ref; bool rv;
  Ref(B &&v) : owned(std::move(v)), ref(nullptr), rv(true) {}
  Ref(const B &v) : owned(), ref(&v), rv(false) {}
  Ref(std::initializer_list<Ref> init) : owned(init), ref(nullptr), rv(true) {}
  template <class... Args, typename std::enable_if<std::is_constructible<B, Args...>::value, int>::type = 0>
  Ref(Args &&...args) : owned(std::forward<Args>(args)...), ref(nullptr), rv(true) {}
  const B &get() const { return ref ? *ref : owned; }
};
struct J {
  std::string s; std::vector<J> kids; bool isarr = false;
  J() {}
  J(const char *p) : s(p) {}
  J(std::string v) : s(std::move(v)) {}
  J(int i) : s(std::to_string(i)) {}
  J(std::initializer_list<Ref<J>> init) : isarr(true) { for (auto &r : init) kids.push_back(r.get()); }
  std::string dump() const {
    if (!isarr) return s;
    std::string o = "["; for (auto &k : kids) o += k.dump() + ","; return o + "]";
  }
};
int main() {
  J a = {{"a", std::string(3, 'x')}};
  J b = {{"a", std::string(3, 'x')}, {"b", 2}};
  J c = {std::string(2, 'y'), 1};
  std::printf("%s %s %s\n", a.dump().c_str(), b.dump().c_str(), c.dump().c_str());
}
