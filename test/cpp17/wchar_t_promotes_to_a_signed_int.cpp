// wchar_t is a signed 32-bit type on x86-64 Linux and promotes to int:
// taken as unsigned int, (wchar_t) -1 < 0 was false and libstdc++'s
// __numeric_traits_integer<wchar_t>::__digits was 32
#include <cstdio>
#include <ext/numeric_traits.h>
int main(int argc, char **) {
  wchar_t m = (wchar_t)-argc;
  constexpr bool neg = (wchar_t)-1 < 0;
  std::printf("%d %d %d %ld %d\n", (int)neg, (int)(m < 0), (int)(m < L'a'), (long)(m + 0),
              (int)__gnu_cxx::__numeric_traits_integer<wchar_t>::__digits);
}
