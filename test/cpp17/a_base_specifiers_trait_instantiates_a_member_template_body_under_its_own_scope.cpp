// std::move_if_noexcept of an unordered_map, and a vector of a class that
// holds one: __move_if_noexcept_cond<T>'s base __and_<__not_<
// is_nothrow_move_constructible<T>>, ...> asks for the map's move noexcept,
// whose _Hashtable::_S_nothrow_move<true> () body was instantiated under
// the base-specifier's scope: "`_No_realloc` was not declared" (cmake's
// cmState.cxx, vector<BuildsystemDirectoryStateType>)
#include <cstdio>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>
struct PM { std::unordered_map<std::string, std::string> Map_; };
template <class T, bool B = std::is_nothrow_move_constructible<T>::value> bool nx (T &) { return B; }
int main () {
  std::unordered_map<std::string, std::string> a{{"k", "v"}};
  std::unordered_map<std::string, std::string> b (std::move_if_noexcept (a));
  std::printf ("%d %d %s\n", (int) a.size (), (int) b.size (), b["k"].c_str ());
  std::vector<PM> v;
  for (int i = 0; i < 9; i++) { v.push_back (PM ()); v.back ().Map_["n"] = std::to_string (i); }
  std::printf ("%d %s %s\n", (int) v.size (), v[0].Map_["n"].c_str (), v[8].Map_["n"].c_str ());
  std::printf ("%d\n", (int) nx (b));
}
