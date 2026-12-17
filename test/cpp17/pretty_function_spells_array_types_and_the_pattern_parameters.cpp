// __PRETTY_FUNCTION__ of a function template instance is written in the
// pattern's terms, n(const T&), with the arguments in [with ...]; arrays
// as g++ spells them: char [4], int (*)[5], const char (&)[2], int [].
#include <cstdio>
template <class T> const char *n(const T &) { return __PRETTY_FUNCTION__; }
template <class T> const char *m() { return __PRETTY_FUNCTION__; }
int main() {
  int a[2][3] = {}; const char s[4] = "abc";
  std::puts(n(a)); std::puts(n(s)); std::puts(m<char[4]>()); std::puts(m<int (*)[5]>()); std::puts(m<const char (&)[2]>()); std::puts(m<int[]>());
}
