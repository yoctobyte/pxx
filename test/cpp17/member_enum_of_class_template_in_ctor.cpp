// A constructor taking a member enum of a class template (gcc machmode.h
// opt_mode<T> (from_int)) kept the pattern's enum in the instance, was not
// viable for opt_mode<X>::from_int, and template<U> opt_mode (const U &)
// silently won. Also the local-first read in CxtDeduceConv.
#include <stdio.h>
enum machine_mode { VOIDm, QI, SI, MAXm };
struct sim { machine_mode m; explicit sim(machine_mode x) : m(x) {} };
template <typename T> class opt_mode { public: enum from_int { dummy = MAXm };
  opt_mode() : m_mode(VOIDm) {} opt_mode(const T &m) : m_mode(m.m) {}
  opt_mode(from_int m) : m_mode(machine_mode(m)) {}
  template <typename U> opt_mode(const U &m) : m_mode(MAXm) {}
  machine_mode else_void() const { return m_mode; } private: machine_mode m_mode; };
opt_mode<sim> f1(machine_mode m) { return opt_mode<sim>::from_int(m); }
opt_mode<sim> f2(machine_mode m) { return opt_mode<sim>(opt_mode<sim>::from_int(m)); }
int main() { opt_mode<sim> a = f1(SI), b = f2(QI); opt_mode<sim> c((opt_mode<sim>::from_int)SI); printf("%d %d %d\n", (int)a.else_void(), (int)b.else_void(), (int)c.else_void()); }
