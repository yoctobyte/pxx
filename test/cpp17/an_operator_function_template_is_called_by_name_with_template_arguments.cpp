// An operator function template called by name with its template arguments,
// `operator()<bool> (value)` (fmt printf.h's arg_converter), read <bool> as
// an expression: "node kind 76". The arguments follow the operator name.
#include <cstdio>
struct C {
  int r = 0;
  void operator() (bool v) { if (v) operator()<bool> (v); else this->operator()<int> (5); }
  template <typename U> void operator() (U v) { r += (int) sizeof (U) * 10 + (int) v; }
  template <typename U> int operator+ (U v) { return (int) v + 1; }
  int plus () { return operator+<long> (4) + this->template operator+<int> (1); }
};
int main () { C c; c (true); c (false); std::printf ("%d %d\n", c.r, c.plus ()); }
