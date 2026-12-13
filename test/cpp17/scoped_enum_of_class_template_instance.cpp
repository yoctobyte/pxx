// a scoped enum nested in a class template is a member of every instance,
// its enumerators of the instance's enum: X<T>::Values::One names one and
// converts to a parameter of type Values (cmake's
// `using CommandArgument = cmCommandLineArgument<bool(...)>;` then
// CommandArgument{ "--help", CommandArgument::Values::Zero, ... })
#include <cstdio>
#include <vector>
template <typename F> struct CLA {
  enum class Values { Zero, One, Size = sizeof(F) };
  enum Plain { P0 = 10, P1 };
  const char* n; Values t; int k;
  CLA(const char* n, Values t, int k) : n(n), t(t), k(k) {}
  bool zero() const { return this->t == Values::Zero; }
  static int f(Values v) { return (int)v + 5; }
  int g() const {
    switch (t) { case Values::Zero: return 100; case Values::One: return 200; default: return 300; }
  }
};
int main() {
  using CA = CLA<bool(int)>;
  std::vector<CA> v = { CA{ "a", CA::Values::One, 3 }, CA{ "b", CA::Values::Zero, 4 } };
  std::printf("%d %d %d %d\n", (int)v[0].t, v[1].k, (int)v[0].zero(), (int)v[1].zero());
  std::printf("%d %d %d\n", CLA<int>::f(CLA<int>::Values::One), v[0].g(), v[1].g());
  std::printf("%d %d %d\n", (int)CLA<double>::Values::Size, (int)CLA<char>::Values::Size, (int)CLA<int>::P1);
  CLA<long>::Values x = CLA<long>::Values::One;
  std::printf("%d\n", (int)(x == CLA<long>::Values::One));
  return 0;
}
