// std::addressof (and __builtin_addressof) of an array is the array's
// address: the operand decayed, and the address was a temporary pointer's,
// so std::cref (str) of a char[11] referred to garbage (fmt args-test).
#include <cstdio>
#include <functional>
#include <vector>
struct Arg { const void *p; template <typename T> Arg (const T &v) : p (&v) {} Arg (const char *s) : p (s) {} };
std::vector<Arg> data;
template <typename T> void emplace (const T &a) { data.emplace_back (a); }
template <typename T> void push (std::reference_wrapper<T> r) { emplace (r.get ()); }
template <typename T> void push2 (std::reference_wrapper<T> r) { const T &x = r.get (); std::printf ("%d ", (int) ((const void *) &x == (const void *) r.get ())); }
int main () {
  char str[] = "1234567890";
  push (std::cref (str));
  push2 (std::cref (str));
  std::reference_wrapper<const char[11]> w = std::cref (str);
  std::printf ("%d %d %d\n", (int) (data[0].p == (const void *) str), (int) (&w.get () == &str), (int) ((const void *) w.get () == (const void *) str));
}
