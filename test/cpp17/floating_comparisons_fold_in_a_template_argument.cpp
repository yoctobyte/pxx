// A comparison of floating constants is a constant expression, as an
// integral one is. libstdc++'s is_signed<_Tp> for an arithmetic _Tp is
// __bool_constant<_Tp(-1) < _Tp(0)>: is_signed<double> was false, and in
// nlohmann's to_json detection (is_unsigned<double> under conjunction) the
// substitution ran away past the depth limit.
#include <cstdio>
#include <type_traits>
template<bool B> struct bc { static constexpr bool value = B; };
template<typename T> struct neg : bc<T(-1) < T(0)> {};
template<int N> struct I { static constexpr int value = N; };
int main()
{
  std::printf("%d %d %d %d\n", (int)std::is_signed<double>::value, (int)std::is_signed<float>::value,
              (int)std::is_unsigned<double>::value, (int)std::is_signed<long double>::value);
  std::printf("%d %d %d\n", (int)neg<double>::value, (int)neg<unsigned>::value, (int)neg<int>::value);
  std::printf("%d %d %d %d\n", (int)bc<(1.5 > 1)>::value, (int)bc<(0.1 + 0.2 == 0.3)>::value,
              (int)bc<(2.0 * 3 <= 6.0)>::value, (int)bc<(1.0f / 3 != 1.0 / 3)>::value);
  std::printf("%d %d %d\n", I<int(2.75)>::value, I<static_cast<int>(-7.9)>::value, I<(int)(10.0 / 4)>::value);
  return 0;
}
