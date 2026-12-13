// a parameter of class template type defaulted to `{}` where the declaration
// seen is the only one so far: the default value-initializes the instance
// (cmake's cmJoin(..., cm::string_view initial = {}), declared only). A
// block-scope declaration keeps the later definition out of the call's way.
#include <cstdio>
template <class T> struct Box { T v; Box() : v(7) {} Box(T x) : v(x) {} };
int main() {
  int boxed(int a, const Box<int>& b = {});
  std::printf("%d %d\n", boxed(1), boxed(2, Box<int>(5)));
  return 0;
}
int boxed(int a, const Box<int>& b) { return a + b.v; }
