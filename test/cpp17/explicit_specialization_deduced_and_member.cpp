// Explicit specializations that pxx silently ignored or over-applied:
// - `template<> int f(char)`: arguments deduced from the signature, never
//   used (the primary ran);
// - `template<> int S::g(int)`: a member template's, likewise, and not
//   static (static is not repeated out of line);
// - `template<> int H<int>::f()`: a member of ONE instance, which went
//   into the pattern, so every H<T> took it;
// - gcc's is-a.h: `template<> template<> bool is_a_helper<D *>::test(B *)`
//   ("cannot instantiate test: test has no definition").
#include <stdio.h>

template <class T> int f(T) { return 1; }
template <> int f<long>(long) { return 2; }
template <> int f(char) { return 3; }

struct S { template <class U> static int g(U) { return 4; } };
template <> int S::g(int) { return 5; }

template <class T> struct H { static int f() { return 1; } int g(); };
template <class T> int H<T>::g() { return 10; }
template <> int H<int>::f() { return 2; }
template <> int H<long>::g() { return 20; }

struct B { int type; };
struct D : B {};
template <typename T> struct is_a_helper { template <typename U> static inline bool test(U *p); };
template <> template <> inline bool is_a_helper<D *>::test(B *p) { return p && p->type == 1; }
template <typename T, typename U> inline bool is_a(U *p) { return is_a_helper<T>::test(p); }
// a member specialization of an instance a partial specialization makes
// (is_a_helper<const T *>): that instance only, not the partial's pattern
template <typename T> struct is_a_helper<const T *> {
  template <typename U> static inline bool test(const U *p) { return is_a_helper<T *>::test(p); }
};
template <> template <> inline bool is_a_helper<const D *>::test(const B *p) { return p->type == 3; }

int main() {
  H<int> a; H<long> b; H<char> c;
  D d; d.type = 1;
  B e; e.type = 2;
  printf("%d %d %d %d %d\n", f(1), f(1L), f((char)1), S::g(1.0), S::g(1));
  printf("%d %d %d %d %d %d\n", H<int>::f(), H<long>::f(), H<char>::f(), a.g(), b.g(), c.g());
  printf("%d %d\n", (int)is_a<D *>((B *)&d), (int)is_a<D *>(&e));
  const B *ce = &e;
  e.type = 3;
  printf("%d\n", (int)is_a_helper<const D *>::test(ce));
  return 0;
}
