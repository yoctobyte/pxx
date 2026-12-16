// Class template argument deduction in a template's body: `AR (p, n)`
// names AR through its deduction guides, not as an injected class name.
// pxx substituted the bare name with the template's own parameters taken
// by depth and index, which were the enclosing function template's:
// f<int>'s AR (p, 2) became AR<int>, and no constructor took a
// const char * (llvm HashBuilder.h's update (ArrayRef (ptr, n)), Parallel.h's
// MutableArrayRef; reported by frank, from LLVM unit tests).
#include <cstddef>
#include <cstdio>
namespace cb {
template <typename T> struct AR {
  const T *d; std::size_t n;
  AR (const T *p, std::size_t k) : d (p), n (k) {}
  AR<T> head () const { return AR (d, 1); }   // its own injected name stays AR<T>
};
template <typename T> AR (const T *, std::size_t) -> AR<T>;
template <class X> int f (const char *p) { return (int) AR (p, 2).n; }
template <class X> int g (const char *p) { return (int) AR (reinterpret_cast<const unsigned char *> (p), 3).n; }
template <class X> int h (const X *p) { return (int) AR (p, 4).head ().n + (int) sizeof (*AR (p, 4).d); }
template <class X> struct H {
  int r = 0;
  void update (const char *p, std::size_t n) { auto a = AR (p, n); r = (int) a.n + a.d[0]; }
};
int run () {
  H<long> hh;
  hh.update ("ab", 2);
  std::printf ("%d %d %d %d\n", f<int> ("ab"), g<int> ("ab"), h<short> (nullptr), hh.r);
  return 0;
}
}
int main () { return cb::run (); }
