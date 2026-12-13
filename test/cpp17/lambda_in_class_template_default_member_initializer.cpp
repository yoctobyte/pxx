// A lambda in a class template's default member initializer gets its own
// closure type in each instance. pxx instantiated the initializer without
// cloning the closure: it kept the pattern's `operator() (D)`, a direct call
// had no viable operator(), and converting it to std::function stopped in
// std::function's constructor ("a dependent name outside a template
// instantiation", _M_not_empty_function). llvm cl::opt's
// `std::function<void (const DataType &)> Callback = [] (const DataType &) {};`
// stopped every unit that declares a cl::opt.
#include <functional>
#include <stdio.h>
template <class D> struct opt {
  D v{};
  int k = [] (D x) { return (int) x * 2; } (D (21));
  std::function<void (const D &)> Callback = [] (const D &) {};
  std::function<int (D)> twice = [] (D x) { return (int) (x + x); };
  void set (const D &x) { v = x; Callback (x); }
};
int main () {
  opt<int> o;
  o.set (3);
  opt<long> l;
  l.set (5L);
  printf ("%d %d %d %ld %d\n", o.k, o.v, o.twice (4), l.v, l.twice (6));
}
