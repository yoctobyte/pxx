// Two function templates whose signatures differ only in the arguments of a
// template-id inside an expression (`all<is_integral<U>>` against
// `all<is_floating_point<U>>`, a variable template in an enable_if
// condition) are two templates, not one declared twice: both compete.
// pxx compared the expressions without their template arguments, kept
// only the later declaration, and f(1) found no viable function.
#include <cstdio>
#include <type_traits>

template <class... B> constexpr bool all = (B::value && ...);
template <class B> constexpr bool one = B::value;

// in a non-type template parameter's type (the backlog report's shape)
template <class U, std::enable_if_t<all<std::is_integral<U>>, bool> = true> int f(U) { return 1; }
template <class U, std::enable_if_t<all<std::is_floating_point<U>>, bool> = true> int f(U) { return 2; }

// in the return type, through a non-pack variable template
template <class U> typename std::enable_if<one<std::is_integral<U>>, int>::type g(U) { return 3; }
template <class U> typename std::enable_if<one<std::is_pointer<U>>, int>::type g(U) { return 4; }

// a declaration and its definition spelled alike still make one template
template <class U> std::enable_if_t<all<std::is_integral<U>>, int> h(U);
template <class U> std::enable_if_t<all<std::is_integral<U>>, int> h(U u) { return (int)u + 5; }

int main() {
  int x = 0;
  printf("%d %d %d %d %d\n", f(1), f(1.0), g(7), g(&x), h(1));
  return 0;
}
