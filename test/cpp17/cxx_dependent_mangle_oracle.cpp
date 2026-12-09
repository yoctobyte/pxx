// Oracle for test/cpp17/cxx_dependent_mangle.pas: the function template
// specializations below have dependent signatures (decltype, typename
// Q::name, expressions in template arguments). Every symbol the test
// prints must be one g++ emits for this file.
template <bool B, class T = void> struct enable_if {};
template <class T> struct enable_if<true, T> { typedef T type; };
template <class T> struct is_int { static constexpr bool value = false; };
template <> struct is_int<int> { static constexpr bool value = true; };
template <int N> struct Arr {};
struct HT { typedef long type; int x; };
int g(int);
int g(long);
template <class T> auto f1(T t) -> decltype(t + 1) { return t + 1; }
template <class T> auto f2(T t) -> decltype(t) { return t; }
template <class T, class U> auto f3(T t, U u) -> decltype(t * u) { return t * u; }
template <class T> typename T::type f4(T) { return 0; }
template <class T> typename enable_if<is_int<T>::value, int>::type f5(T) { return 0; }
template <class T> auto f6(T t) -> decltype(g(t)) { return 0; }
template <class T> typename enable_if<sizeof(T) == 4, int>::type f7(T) { return 0; }
template <class T> auto f8(T t) -> decltype(t.x) { return 0; }
template <class T> typename enable_if<!is_int<T>::value, int>::type f9(T) { return 0; }
template <int N> void f10(Arr<N + 1>) {}
template <class T> auto f11(T t) -> decltype(-t) { return -t; }
template <class T> auto f12(T *p) -> decltype(*p) { return *p; }
template <class T> auto f13(T t) -> decltype(T(t)) { return t; }
template <class T> auto f14(T t, T u) -> decltype(t < u) { return t < u; }
void use() {
  HT h; int i = 0;
  f1(1); f2(1); f3(1, 2.0); f4(h); f5(1); f6(1); f7(1); f8(h); f9('c'); f10<2>(Arr<3>()); f11(1); f12(&i); f13(1); f14(1, 2);
}
