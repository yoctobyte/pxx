// googletest 1.15 gmock-matchers.h: `operator ::testing::Matcher<T> () const`.
// `operator ::` was read as an operator named `::` (and before that as
// the qualifier `operator::`), so every gmock unit failed.
#include <stdio.h>
namespace testing {
template <class T> struct Matcher { int v; explicit Matcher(int x) : v(x) {} };
template <class D> struct Base {
  template <class T> operator ::testing::Matcher<T>() const { return ::testing::Matcher<T>(sizeof(T)); }
};
struct Eq : Base<Eq> {};
struct P { operator ::testing::Matcher<char>() const { return ::testing::Matcher<char>(9); } };
}
int main() { testing::Matcher<double> m = testing::Eq(); testing::Matcher<char> c = testing::P(); printf("%d %d\n", m.v, c.v); }
