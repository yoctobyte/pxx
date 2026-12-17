// A call folded in an instance's member signature names the instance's own
// member: std::tuple<A, B, C>'s operator= (__conditional_t<__assignable<
// const _Elements &...> (), ...>) folded through the pattern's (or another
// instance's) __assignable, whose body had no _Elements: "a dependent name
// outside a template instantiation" (nlohmann unit-constructor1).
#include <cstdio>
#include <string>
#include <tuple>
int main () {
  double d = 1.5; int i = 2; long l = 3;
  std::tuple<const double &, const int &, const long &> t (d, i, l);
  std::tuple<const double &, const int &, const long &> u = t;
  std::tuple<const double &> one (d);
  std::tuple<const double &> two = one;
  std::tuple<int, std::string, double> a (1, "two", 3.5), b;
  b = a;
  std::tuple<int, std::string, double> c = std::move (b);
  int x = 0, y = 0;
  std::tie (x, y) = std::make_tuple (7, 8);
  std::printf ("%d %d %g %g %d %s %g %d %d\n", (int) std::get<2> (u), std::get<1> (u), std::get<0> (u), std::get<0> (two),
               std::get<0> (c), std::get<1> (c).c_str (), std::get<2> (a), x, y);
}
