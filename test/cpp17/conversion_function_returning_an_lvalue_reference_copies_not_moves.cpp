// std::string x = v; with v a class converting to const std::string&:
// a copy; the referenced string must be left alone
#include <cstdio>
#include <string>
#include <string_view>
static const std::string Empty;
class V {
public:
  explicit V(const std::string* p) noexcept : P(p) {}
  const std::string& operator*() const noexcept { return P ? *P : Empty; }
  explicit operator bool() const noexcept { return P != nullptr; }
  operator const std::string&() const noexcept { return this->operator*(); }
  explicit operator std::string_view() const noexcept { return this->operator*(); }
private:
  const std::string* P;
};
static std::string Store = "a value long enough to live on the heap, not in SSO";
static V Get() { return V(&Store); }
static std::string Store2 = "a second value long enough to live on the heap, too";
static std::string Store3 = "a third value long enough to live on the heap, as well";
struct M { std::string *p; operator std::string &&() const { return static_cast<std::string &&>(*p); } };
struct L { std::string *p; operator std::string &() const { return *p; } };
struct B { operator std::string() const { return "by value"; } };
static const char *which(const std::string &) { return "copy"; }
static const char *which(std::string &&) { return "move"; }
int main()
{
  std::string a = Get();
  std::string b = Get();
  std::printf("[%s] [%s] [%s]\n", a.c_str(), b.c_str(), Store.c_str());
  std::string c = L{&Store2};
  std::printf("[%s] [%s] %s\n", c.c_str(), Store2.c_str(), which(L{&Store2}));
  std::string d = M{&Store3};
  std::printf("[%s] [%s] %s\n", d.c_str(), Store3.c_str(), which(M{&Store3}));
  std::string e = B{};
  std::printf("[%s] %s %s\n", e.c_str(), which(B{}), which(Get()));
  return 0;
}
