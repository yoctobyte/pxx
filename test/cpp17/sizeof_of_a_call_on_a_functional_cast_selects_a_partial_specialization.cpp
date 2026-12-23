// A partial specialization chosen by enable_if_t<sizeof (f (T ())) != 0>:
// T appears only as the target of the functional cast T (). pxx did not see
// that the operand names a parameter, left the sizeof unsubstituted, and the
// specialization never matched. fmt's has_isfinite<long> was false, its
// fallback isfinite compared against long (infinity), and a zero duration
// printed as "inf" (chrono-test format_specs).
#include <cmath>
#include <cstdio>
#include <type_traits>

int g (int);
double g (double);

template <typename T, typename = void> struct has_isfinite : std::false_type {};
template <typename T> struct has_isfinite<T, std::enable_if_t<sizeof (std::isfinite (T ())) != 0>> : std::true_type {};

template <typename T, typename = void> struct has_g : std::false_type {};
template <typename T> struct has_g<T, std::enable_if_t<sizeof (g (T ())) != 0>> : std::true_type {};

template <typename T, typename = void> struct has_g_void : std::false_type {};
template <typename T> struct has_g_void<T, std::void_t<decltype (g (T ()))>> : std::true_type {};

template <typename T, std::enable_if_t<std::is_integral<T>::value && has_isfinite<T>::value, int> = 0>
bool finite (T) { return true; }
template <typename T, std::enable_if_t<!has_isfinite<T>::value, int> = 0>
bool finite (T) { return false; }

int main () {
  std::printf ("%d %d %d\n", (int) has_isfinite<long>::value, (int) has_isfinite<double>::value, (int) has_isfinite<int>::value);
  // g (long ()) is ambiguous: no specialization
  std::printf ("%d %d %d %d\n", (int) has_g<long>::value, (int) has_g<double>::value, (int) has_g_void<long>::value,
               (int) has_g_void<int>::value);
  std::printf ("%d\n", (int) finite (0L));
  return 0;
}
