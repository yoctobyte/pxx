// A member function of a class template whose trailing return type is
// decltype (member.f ()): the member is the instance's, of its substituted
// type, and `this` the instance's. fmt scan.h's scan_data<Range, T...>::
// begin () const -> decltype (range_.begin ()) was "member access on a
// non-class (Range const)" (scan-test).
#include <cstdio>
#include <string>
template <typename Range, typename... T> class sd {
  Range range_;
 public:
  sd (Range r) : range_ (r) {}
  auto begin () const -> decltype (range_.begin ()) { return range_.begin (); }
  auto size () const -> decltype (range_.size ()) { return range_.size (); }
};
int main () { std::string s = "abc"; sd<std::string, int> d (s); std::printf ("%c %d\n", *d.begin (), (int) d.size ()); }
