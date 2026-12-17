// A member array bound that cannot fold when the class template is
// instantiated (`buffer[std::max ({sizeof (Ts)...})]`) is substituted per
// instance. Two instances never share one bound, whatever order they are
// laid out in.
#include <algorithm>
#include <cstdio>
template <class... Ts> struct U { char buffer[std::max({sizeof(Ts)...})]; };
struct Big { char c[40]; };
struct V { int k; U<double, int> d; };
int main() {
  U<char, Big> v;
  U<short> w;
  U<int, char> x;
  std::printf("%zu %zu %zu %zu %zu\n", sizeof(V), sizeof(V::d), sizeof(v), sizeof(w), sizeof(x));
}
