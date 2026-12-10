// equal to g++: `extern template class basic_ostringstream<char>;` leaves
// the instance's members and vtable to libstdc++.so, as g++ -O0 calls
// them; the object pxx lays out around them must be the library's: a base
// with virtual bases is its non-virtual part (basic_ostream is 8 bytes
// here, _M_stringbuf follows, basic_ios comes last at 112), and every
// conversion to the virtual base lands there. `my << "x"` with my derived
// from std::ostream finds std::operator<< through the base's namespace.
#include <sstream>
#include <iostream>
#include <stdio.h>
struct my : std::ostream { my (std::streambuf *b) : std::ostream (b) { } };
static void put (std::ostream &r, const char *s) { r << s; }
int main ()
{
  std::ostringstream o;
  o << "x" << 7;
  std::ostream &r = o;
  put (r, "-");
  std::ios *p = &o; std::ios &b = o; std::ios *q = &r;
  printf ("[%s] %ld %ld %ld\n", o.str ().c_str (), (long) ((char *) p - (char *) &o),
          (long) ((char *) &b - (char *) &o), (long) ((char *) q - (char *) &o));
  my m (std::cout.rdbuf ());
  m << "m " << 42 << '\n';
  std::cout.flush ();
  return 0;
}
