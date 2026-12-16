// An explicit specialization's argument written as a member type of
// concrete classes (fmt's `template <> struct buffer_sizes<long_double>`,
// long_double being std::conditional<C, long double, no_long_double>::type)
// names that type. It stayed as written, matched no use, and
// buffer_sizes<long_double>::hex took the incomplete primary: "`hex` was
// not declared".
#include <cstdio>
#include <cstddef>
#include <type_traits>
namespace d { struct no_ld { double v; }; }
using long_double = std::conditional<sizeof (long double) != 1, long double, d::no_ld>::type;
template <typename F> struct bs;
template <> struct bs<float> { static constexpr size_t hex = 16; };
template <> struct bs<double> { static constexpr size_t hex = 24; };
template <> struct bs<long_double> { static constexpr size_t scientific = 44; static constexpr size_t hex = 40; };
template <class T> struct tr { using type = T; };
template <> struct bs<tr<char>::type> { static constexpr size_t hex = 7; };
inline int f (long_double v) { char buffer[bs<long_double>::hex]; return (int) sizeof (buffer); }
int main () {
  std::printf ("%d %d %d %d\n", f (long_double ()), (int) bs<float>::hex, (int) bs<char>::hex,
               (int) bs<long double>::scientific);
}
