// A class nested in a class template and defined out of the class
// (`template <typename C> class IS<C>::sentry { ... };`) after an instance
// of the template was made: the instance's copy of the nested class was
// cloned from the bare declaration and never got the members, so it had
// no constructors. <istream> does exactly this: its explicit specialization
// declarations (`template<> basic_istream<char>& basic_istream<char>::
// getline (...)`) instantiate basic_istream<char> before
// basic_istream::sentry is defined, and every `is >> x` failed with "no
// constructor of `sentry` takes 2 arguments" (ninja's util.cc).
#include <stdio.h>
#include <sstream>
#include <string>

template <typename C> struct IS {
  class sentry;
  friend class sentry;
  int ok = 1;
  template <typename V> int extract (V &v);
  int plain ();
  int other (int);
};
template <> int IS<char>::other (int);

template <typename C> class IS<C>::sentry {
  bool ok_;
public:
  explicit sentry (IS<C> &is, bool noskip = false);
  explicit operator bool () const { return ok_; }
};
template <typename C> IS<C>::sentry::sentry (IS<C> &is, bool noskip) : ok_ (is.ok && !noskip) {}
template <typename C> template <typename V> int IS<C>::extract (V &v) { sentry s (*this, false); if (s) { v = 7; return 1; } return 0; }
template <typename C> int IS<C>::plain () { sentry s (*this); return s ? 2 : 0; }
template <> int IS<char>::other (int x) { return x; }

int main ()
{
  IS<char> is;
  int v = 0;
  int r = is.extract (v);
  std::istringstream in ("42 7 word");
  int a = 0, b = 0;
  std::string w;
  in >> a >> b >> w;
  printf ("%d %d %d %d | %d %d %s\n", r, v, is.plain (), is.other (5), a, b, w.c_str ());
  return 0;
}
