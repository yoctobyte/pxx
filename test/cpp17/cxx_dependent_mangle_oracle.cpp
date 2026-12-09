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
namespace std { template <class T> T &&declval() noexcept; }
int h(int);
template <class... Ts> struct L {};
struct S { int f(); int x; };
template <class T> auto g1(T t) -> decltype(std::declval<T>() + 1) { return t + 1; }
template <class T> auto g2(T t) -> decltype(h(t)) { return 0; }
template <class... Ts> void g3(L<Ts *...>) {}
template <class... Ts> auto g4(Ts... a) -> decltype(sizeof...(Ts)) { return 0; }
template <class... Ts> auto g5(Ts... a) -> decltype(h(a...)) { return 0; }
template <class T> auto g6(T t) -> decltype(t.f()) { return 0; }
template <class T> auto g7(T *p) -> decltype(p->x) { return 0; }
template <class T> auto g8(T t) -> decltype(static_cast<long>(t)) { return 0; }
template <class T> auto g9(T t) -> decltype(t ? 1 : 2) { return 0; }
template <class T> auto g10(T t) -> decltype(t[0]) { return t[0]; }
struct P { int a; int b; };
template <class... Ts> auto k1(Ts... a) -> decltype((a + ...)) { return (a + ...); }
template <class... Ts> auto k2(Ts... a) -> decltype((... + a)) { return (... + a); }
template <class... Ts> auto k3(Ts... a) -> decltype((a + ... + 0)) { return (a + ... + 0); }
template <class... Ts> auto k4(Ts... a) -> decltype((0 + ... + a)) { return (0 + ... + a); }
template <class T> auto k5(T t) -> decltype(new T(t)) { return new T(t); }
template <class T> auto k6(T *p) -> decltype(delete p) { delete p; }
template <class T> auto k7(T t) -> decltype(throw t) { throw t; }
template <class T> auto k8(T t) -> decltype(T{t}) { return T{t}; }
template <class T> auto k9(T t) -> decltype(P{t, t}) { return P{t, t}; }
template <class T> auto k10(T t) -> decltype(new T[3]) { return new T[3]; }
template <class T> auto k11(T t) -> decltype(t = t) { return t; }
template <class T> auto k12(T t) -> decltype(t++) { return t; }
template <class T> auto k13(T t) -> decltype(++t) { return t; }
template <class T> auto k14(T t) -> decltype((t, 1)) { return 1; }
template <class T> auto k15(T t) -> decltype(sizeof(t)) { return 0; }
template <class T> auto k16(T t) -> decltype(alignof(T)) { return 0; }
template <class T> auto k17(T t) -> decltype(noexcept(t)) { return 0; }
template <class T> auto k18(T t) -> decltype((t)) { return t; }
template <class T> auto k19(T t) -> decltype(t + 1.5) { return 0; }
template <class T> auto k20(T t) -> decltype(t + true) { return 0; }
void use() {
  HT h; int i = 0;
  S s; int a[2] = {0, 0};
  g1(1); g2(1); g3(L<int *, char *>()); g4(1, 2); g5(1); g6(s); g7(&s); g8(1); g9(1); g10(a);
  k1(1, 2); k2(1, 2); k3(1, 2); k4(1, 2); k5(1); k6(&i); k7(1); k8(1); k9(1); k10(1);
  k11(1); k12(1); k13(1); k14(1); k15(1); k16(1); k17(1); k18(1); k19(1); k20(1);
  f1(1); f2(1); f3(1, 2.0); f4(h); f5(1); f6(1); f7(1); f8(h); f9('c'); f10<2>(Arr<3>()); f11(1); f12(&i); f13(1); f14(1, 2);
}
