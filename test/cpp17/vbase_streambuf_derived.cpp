// A class deriving from std::ostream with its own streambuf: its C1 hands
// libstdc++'s basic_ostream C2 a sub-VTT, and the streambuf subclass links
// against the library's seekpos(fpos<__mbstate_t>) (a typedef-named
// anonymous struct mangles by the typedef name).
#include <iostream>
#include <sstream>
#include <streambuf>
#include <string>
struct countbuf : std::streambuf {
  std::string s;
  int overflow (int c) override { if (c != EOF) s += (char) c; return c; }
};
struct mystream : std::ostream {
  countbuf buf;
  mystream () : std::ostream (&buf) {}
};
int main () {
  mystream m;
  m << "x=" << 42 << ' ' << 2.5;
  std::cout << m.buf.s << " " << m.buf.s.size () << std::endl;
  std::ostringstream o;
  o << "y" << 7;
  std::cout << o.str () << std::endl;
  return 0;
}
