#include <cstdio>
#include <type_traits>
#include <string>
template <class T, bool = std::is_trivially_destructible<T>::value> struct S { T x; };
template <class T, bool = std::is_trivially_copy_constructible<T>::value && std::is_trivially_destructible<T>::value> struct S2 { T x; };
template <typename T, bool C, bool M> int Tester() { return (int)sizeof(T) * 100 + (int)C * 10 + (int)M; }
template <typename... T> int Packed() { return (int)sizeof...(T); }
int main() {
  std::printf("%d %d %d %d\n", Tester<S<int>, false, true>(), Tester<S2<std::string>, true, false>(),
              Packed<S<char>, S2<long>, int>(), Tester<S2<double>, false, false>());
}
