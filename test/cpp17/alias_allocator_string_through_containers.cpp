// jsoncpp's (cmake Utilities/cmjsoncpp) String: a basic_string whose
// allocator is an alias template, `Allocator<char>` =
// `std::conditional<..., SecureAllocator<T>, std::allocator<T>>::type`.
// The alias specialization keyed the instance cache by its spelling, not
// by the type it names, so every use made a new basic_string instance
// and json_value.cpp ran for over 15 minutes. Keyed by the substituted
// type, it is one instance (std::string's).
#include <cstdio>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>
template <typename T> using Allocator = typename std::conditional<false, int, std::allocator<T>>::type;
using String = std::basic_string<char, std::char_traits<char>, Allocator<char>>;
using OStringStream = std::basic_ostringstream<String::value_type, String::traits_type, String::allocator_type>;
static int same = std::is_same<String, std::string>::value;
int main () {
  OStringStream o; o << "ab" << 12; String s = o.str ();
  std::vector<String, Allocator<String>> v; v.push_back (s);
  std::string t = v[0];
  printf ("%s %zu %d %s\n", v[0].c_str (), v.size (), same, t.c_str ());
}
