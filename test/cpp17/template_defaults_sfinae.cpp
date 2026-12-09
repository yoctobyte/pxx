// Template machinery libstdc++ leans on, each equal to g++:
// - X<args>::name where X's partial specialization is chosen by folded
//   default arguments (make_unsigned_t<long> is
//   __make_unsigned_selector<long, true, false>), at parse time
// - parenthesised constant expressions in template arguments
// - enable_if on a non-type template parameter's type removes a candidate
// - an anonymous union member of a class template instance
// - decltype(e) inside an instantiated body (if constexpr on is_pointer)
extern "C" int printf(const char*, ...);

template<bool B> struct bc { static constexpr bool value = B; };
template<class T> struct bt { static constexpr bool value = sizeof(T) == 8; };
template<class T, bool I = bc<true>::value> class s1;
template<class T> class s1<T, true> { public: using type = unsigned long; };
template<class T, bool I = bt<T>::value> class s2;
template<class T> class s2<T, true> { public: using type = short; };
template<class T, bool I = bc<(sizeof(T) == 8)>::value, bool E = __is_enum(T)> class s3;
template<class T> class s3<T, true, false> { public: using type = char; };
typedef s1<long>::type A1;
typedef s2<long>::type A2;
typedef s3<long>::type A3;

template<bool B, class T = void> struct ei { };
template<class T> struct ei<true, T> { typedef T type; };
template<class U, typename ei<(sizeof(U) == 4), bool>::type = true> int g(U) { return 1; }
template<class U, typename ei<!(sizeof(U) == 4), bool>::type = false> int g(U) { return 2; }
template<class U, typename ei<sizeof(U) == 4, int>::type* = nullptr> int h(U) { return 3; }
template<class U, typename ei<sizeof(U) != 4, int>::type* = nullptr> int h(U) { return 4; }

template<class C> struct S {
  union { C buf[8]; long cap; };
  int n;
  S() : n(3) { buf[0] = 'a'; buf[1] = 'z'; }
  C first() const { return buf[0]; }
};

template<class I> I id(I x) { return x; }
template<class T> struct isp { static constexpr bool value = false; };
template<class T> struct isp<T*> { static constexpr bool value = true; };
template<class I> int f(I a) { if constexpr (isp<decltype(id(a))>::value) return 1; else return 2; }

int main() {
  printf("%d %d %d\n", (int)sizeof(A1), (int)sizeof(A2), (int)sizeof(A3));
  printf("%d %d %d %d\n", g(1), g(1.0), h(1), h(1.0));
  S<char> s;
  printf("%c%c %d\n", s.first(), s.buf[1], s.n);
  int k = 0;
  printf("%d %d\n", f(&k), f(3));
  return 0;
}
