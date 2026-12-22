// `auto x {e}` with one element takes e's type ([dcl.type.auto.deduct],
// C++17); only `auto x = {e}` makes a std::initializer_list. pxx left x
// undeduced: `if (auto t {f ()}; t == 4)` was "invalid operands to `==`
// (auto, int)".
#include <cstdio>
#include <initializer_list>
#include <type_traits>
int f () { return 4; }
int main () {
  int r = 0;
  if (auto t {f ()}; t == 4) r += 1;
  switch (auto u {f () + 1}; u) { case 5: r += 10; break; default: break; }
  for (auto w {f ()}; w == 4; w++) r += 100;
  auto s {f ()};
  const auto c {'z'};
  auto l = {f ()};
  auto m = {1, 2, 3};
  std::printf ("%d %d %d %d %d %d\n", r, (int) std::is_same<decltype (s), int>::value,
               (int) std::is_same<decltype (c), const char>::value, (int) l.size (), (int) m.size (), s + c);
  return 0;
}
