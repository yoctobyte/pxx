// SFINAE oracle for test/cpp17/cxx_sfinae.pas: each call prints which
// overload g++ chose (1 or 2); cxx_sfinae.pas must print the same lines.
#include <cstdio>
template <bool B, class T = void> struct enable_if {};
template <class T> struct enable_if<true, T> { typedef T type; };
template <class T> struct is_int { static constexpr bool value = false; };
template <> struct is_int<int> { static constexpr bool value = true; };
struct HT { typedef long type; };
template <class U> using ptr = U *;

template <class T> struct is_ptr { static constexpr bool value = false; };
template <class T> struct is_ptr<T *> { static constexpr bool value = true; };

template <class T> typename enable_if<is_int<T>::value, int>::type f(T) { return 1; }
template <class T> typename enable_if<is_ptr<T>::value, int>::type f(T) { return 2; }
template <class T> typename enable_if<is_int<T>::value, int>::type g(T) { return 1; }
template <class T> typename enable_if<!is_int<T>::value, int>::type g(T) { return 2; }
template <class T> int k(typename T::type) { return 1; }
template <class T> int k(int) { return 2; }
template <class T> int m(ptr<T>) { return 1; }
template <class T, class = typename T::type> int n(T) { return 1; }
template <class T> int n(T *) { return 2; }
template <class U, class = typename U::type> using rq = int;
template <class T> rq<T> q(T) { return 1; }
template <class T> typename enable_if<is_int<T>::value, int>::type q(T) { return 2; }

int main() {
  int i = 0;
  std::printf("f(1) %d\n", f(1));
  std::printf("f(&i) %d\n", f(&i));
  std::printf("g(1) %d\n", g(1));
  std::printf("g('c') %d\n", g('c'));
  std::printf("k<int>(0L) %d\n", k<int>(0L));
  std::printf("k<HT>(0L) %d\n", k<HT>(0L));
  std::printf("m(&i) %d\n", m(&i));
  std::printf("n(HT()) %d\n", n(HT()));
  std::printf("n(&i) %d\n", n(&i));
  std::printf("q(1) %d\n", q(1));
  std::printf("q(HT()) %d\n", q(HT()));
  return 0;
}
