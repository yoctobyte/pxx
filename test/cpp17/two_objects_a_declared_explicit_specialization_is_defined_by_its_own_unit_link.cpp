// A function template's explicit specialization that a header only
// declares (`template<> istream &getline (istream &, string &, char);` in
// libstdc++'s basic_string.h) is defined by one unit, here PART_B, never by
// the primary's body in every caller: each pxx object defined getline
// strong and cmake did not link. Also: a specialization declared, then
// defined later in the same unit, and one deduced from its signature.
#include <cstdio>
#include <sstream>
#include <string>
template <class T> int pick (T) { return 1; }
template <> int pick<char> (char);          // defined in PART_B only
template <class T> int later (T) { return 10; }
template <> int later<int> (int);           // defined below, same unit
template <class T> int ded (T *) { return 100; }
template <> int ded (double *);             // arguments from the signature
#ifdef PART_B
template <> int pick<char> (char) { return 2; }
template <> int ded (double *) { return 200; }
int other () { std::istringstream in ("p,q"); std::string s; std::getline (in, s, ','); return pick ('x') + (s == "p"); }
#else
int other ();
template <> int later<int> (int) { return 20; }
int main () {
  std::istringstream in ("a,b\nc"); std::string s, t;
  std::getline (in, s, ','); std::getline (in, t);
  double d = 0; long l = 0;
  std::printf ("%s %s %d %d %d %d %d %d\n", s.c_str (), t.c_str (), pick ('c'), pick (5), later (1), later (1.0), ded (&d), ded (&l));
  std::printf ("%d\n", other ());
}
#endif
