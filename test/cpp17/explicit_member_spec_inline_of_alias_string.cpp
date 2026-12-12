// jsoncpp's Value: `template <> inline String Value::as<String>() const`,
// an inline explicit specialization of a member template whose argument
// is spelled through an alias (String = basic_string<..., Allocator<char>>).
// The use `r.as<String> ()` looked the specialization up by the argument
// list as written and missed it, so it was never emitted (undefined
// symbol _ZNK1V2asINSt7__cxx1112basic_string...). The out-of-line
// operator[] definitions must also match their in-class declarations
// through the alias (char_traits<char> is an explicit specialization).
#include <cstdio>
#include <string>
#include <type_traits>
template <typename T> using Allocator = typename std::conditional<false, int, std::allocator<T>>::type;
using String = std::basic_string<char, std::char_traits<char>, Allocator<char>>;
struct V {
  int k = 0;
  String s_ = "q";
  template <typename T> T as () const;
  String asString () const { return s_; }
  V &operator[] (const char *key);
  V &operator[] (const String &key);
  const V &operator[] (const String &key) const;
};
template <> inline String V::as<String> () const { return asString (); }
template <> inline int V::as<int> () const { return k * 10; }
V &V::operator[] (const char *key) { k = 1; return *this; }
V &V::operator[] (const String &key) { k = 2; return *this; }
V const &V::operator[] (const String &key) const { printf ("cs %zu\n", key.size ()); return *this; }
int main () {
  V r; const V *n = &r; String s = "ab";
  n = &((*n)[s]); r[s];
  printf ("%d %s %d\n", r.k, r.as<String> ().c_str (), r.as<int> ());
  r["x"]; printf ("%d\n", r.k);
}
