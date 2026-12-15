// explicit specializations that name no template arguments, which are
// deduced from their type ([temp.expl.spec]/11): `template <> bool get
// (int, bool *)` of `template <class T> T get (int, T *)`, the primary only
// declared (cmake's cmGeneratorTarget_CompatibleInterface.cxx). Both
// specializations were mangled as the primary, _Z3getiPT_, one symbol
// for two bodies, and the program crashed.
#include <cstdio>
template <typename T> T get (int v, T *);
template <> bool get (int v, bool *) { return v != 0; }
template <> const char *get (int v, const char **) { return v ? "yes" : "no"; }
template <typename T> T use (int v) { return get<T> (v, static_cast<T *> (nullptr)); }

// two templates of one name: each specialization goes to the one whose
// type it has
template <typename T> int pick (T, int);
template <typename T> int pick (T *, long);
template <> int pick (char, int) { return 1; }
template <> int pick (char *, long) { return 2; }

// a member template of a class
struct S {
  template <typename T> static T conv (const T &, int);
};
template <> double S::conv (const double &d, int k) { return d * k; }
template <> int S::conv (const int &i, int k) { return i + k; }

int main () {
  char c = 'x';
  std::printf ("%d %s %d %s\n", (int) use<bool> (2), use<const char *> (0), (int) use<bool> (0), use<const char *> (1));
  std::printf ("%d %d\n", pick (c, 0), pick (&c, 0L));
  std::printf ("%.1f %d\n", S::conv (1.5, 2), S::conv (3, 4));
  return 0;
}
