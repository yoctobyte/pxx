// const T & from a string literal (const char[21]) deduces T = char[21]:
// an array's cv is its element's. pxx deduced const char[21], so a
// constraint on the decayed type (cmake's enable_if_pathable) rejected
// the template, and a converting overload was taken instead, silently,
// or ambiguously (cmCMakePath::Append in cmLocalUnixMakefileGenerator3).
#include <stdio.h>
#include <filesystem>
#include <string>
#include <string_view>
#include <type_traits>
template <typename T, typename = void> struct pathable : std::false_type {};
template <> struct pathable<std::string> : std::true_type {};
template <typename T>
struct pathable<T, std::enable_if_t<std::is_same<char *, typename std::decay<T>::type>::value, void>>
  : std::bool_constant<std::is_same<char *, typename std::decay<T>::type>::value> {};
template <typename T> using enable_if_pathable = std::enable_if_t<pathable<T>::value, int>;
struct P {
  int last = 0;
  P () = default;
  template <typename Source, typename = enable_if_pathable<Source>> P (const Source &) {}
  P &Append (const P &) { last = 1; return *this; }
  P &Append (const std::filesystem::path &) { last = 6; return *this; }
  template <typename Source, typename = enable_if_pathable<Source>>
  P &Append (const Source &) { last = 5; return *this; }
};
template <typename T> int probe (const T &) { return (int) sizeof (T) * 10 + (std::is_const<std::remove_extent_t<T>>::value ? 1 : 0); }
template <typename T, int N> int probeN (const T (&)[N]) { return N * 10 + (std::is_const<T>::value ? 1 : 0); }
int main () {
  const int ci[3] = { 1, 2, 3 }; char buf[4] = "ab";
  printf ("%d %d %d %d\n", probe ("abc"), probe (ci), probe (buf), probeN ("abcd"));
  P p;
  printf ("%d %d %d\n", (int) pathable<char[21]>::value, (int) pathable<const char[21]>::value, p.Append ("compiler_depend.make").last);
  printf ("%d\n", P ().Append ("x").last);
}
