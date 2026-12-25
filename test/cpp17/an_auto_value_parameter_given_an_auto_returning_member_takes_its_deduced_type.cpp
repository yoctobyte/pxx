#include <cstdio>
#include <type_traits>
struct In { long a = 9; auto get() const { return a; } };
template <auto F> struct T { using R = decltype(F); };
int main() {
  std::printf("%d %d\n", (int)std::is_same<decltype(&In::get), long (In::*)() const>::value,
    (int)std::is_same<T<&In::get>::R, long (In::*)() const>::value);
}
