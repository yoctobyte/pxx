#include <stdio.h>
// members of a class template defined out of line, the way libstdc++
// writes basic_ostream: the in-class declaration says `O &` or a typedef of
// O<C>, the definition says O<C> with its own parameter names; and
// `extern template struct O<char>;` (an explicit instantiation declaration)
// declares no empty specialization
template <class C> struct O {
  typedef O<C> self_type;
  typedef C char_type;
  int n = 0;
  O &put(C c);
  self_type &twice(char_type c);
  static int count(const O &o);
};
template <class X> O<X> &O<X>::put(X c) { printf("%c", c); n++; return *this; }
template <class X> O<X> &O<X>::twice(char_type c) { return put(c).put(c); }
template <class X> int O<X>::count(const O<X> &o) { return o.n; }
extern template struct O<char>;
template struct O<char>;
int pick(int (*f)(int)) { return f(20); }
int half(int x) { return x / 2; }
double half(double x) { return x / 2; }
int main() {
  O<char> o;
  o.put(65).twice(66);
  printf(" %d %d\n", O<char>::count(o), pick(half));
  return 0;
}
