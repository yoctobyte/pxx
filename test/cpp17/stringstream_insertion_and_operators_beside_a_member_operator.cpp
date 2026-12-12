// googletest's Message::operator<< (gtest-message.h:128): `*ss_ << val`
// on a std::stringstream, inside a class with its own operator<<.
// <iosfwd> forward-declares basic_iostream, and an instance asked for
// before <istream> defines it was memoized with the forward declaration's
// empty base list. Member lookup then never reached
// basic_ostream::operator<<, and `ss << 3` had no viable function. No
// instance is made from a pattern that is only declared.
#include <stdio.h>
#include <sstream>
#include <iostream>
#include <string>

struct G { int v; };
std::ostream &operator<< (std::ostream &os, const G &g) { return os << "G" << g.v; }

void add (std::iostream &p, int v) { p << v; }

namespace testing {
class Message {
  std::stringstream *ss_;
 public:
  Message () : ss_ (new std::stringstream) {}
  ~Message () { delete ss_; }
  template <typename T> Message &operator<< (const T &val) {
    using ::operator <<;
    *ss_ << val;
    return *this;
  }
  Message &plain (const G &g) { *ss_ << g << ';'; return *this; }
  std::string str () const { return ss_->str (); }
};
}

int main ()
{
  std::stringstream s;
  add (s, 4);
  s << ' ' << 2.5;
  testing::Message m;
  m << 3 << " x " << 2.5 << ' ' << G{7} << std::string ("s");
  m.plain (G{9});
  printf ("%s | %s\n", s.str ().c_str (), m.str ().c_str ());
  return 0;
}
