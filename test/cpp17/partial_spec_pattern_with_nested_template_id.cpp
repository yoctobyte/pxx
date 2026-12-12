// a partial specialization whose pattern holds a closed template-id
// (H<BS<char, Tr<char>, A>>) matches an argument whose Tr<char> is the
// instance: libstdc++'s hash<basic_string<char, char_traits<char>, _Alloc>>,
// so std::hash<std::string> and std::unordered_map<std::string, ...> work
#include <cstdio>
#include <string>
#include <unordered_map>
template <class T> struct H { static const int v = 0; };
template <class C> struct Tr { };
template <class C, class T = Tr<C>, class A = long> struct BS { };
template <class A> struct H<BS<char, Tr<char>, A>> { static const int v = 1; };
template <class A> struct H<BS<int, Tr<int>, A>> { static const int v = 2; };
int main() {
  std::printf("%d %d %d %d\n", H<BS<char>>::v, H<BS<char, Tr<char>, long>>::v, H<BS<int>>::v, H<BS<char, int>>::v);
  std::unordered_map<std::string, int> m;
  m["one"] = 1; m["two"] = 2;
  std::printf("%d %d %zu\n", m["one"], m["two"], m.size());
  std::printf("%d\n", std::hash<std::string>()(std::string("x")) == std::hash<std::string>()(std::string("x")));
  return 0;
}
