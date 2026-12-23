// Compiled twice, with and without PART_B, and linked: two objects that use a
// locale facet of an `extern template class` instance. libstdc++ declares
// `extern template class __cxx11::numpunct<char>;` in locale_facets.tcc,
// after numpunct<char> already exists; pxx marked only instances made later,
// so the static member `locale::id numpunct<char>::id` was an exported
// definition in each object: "multiple definition" at link (fmt's
// printf-test and xchar-test). It is the library's: an external reference.
#include <cstdio>
#include <locale>
#include <sstream>

template <typename T> struct Facet {
  static int id;
  virtual ~Facet () {}
  int put (int x) const { return do_put (x); }
  virtual int do_put (int x) const;
};
template <typename T> int Facet<T>::id;

// inline explicit specializations of members, as in a header (gcc's
// is_a_helper <rtx_insn *>::test): both objects have them, and must link
template <typename T> struct Helper {
  template <typename U> static bool test (U *p);
  int get (T v);
  static constexpr int cget (T v);
};
template <> template <> inline bool Helper<long *>::test (int *p) { return *p == 3; }
template <> inline int Helper<int>::get (int v) { return v + 1; }
template <> constexpr int Helper<int>::cget (int v) { return v + 2; }
static int use_helpers (int v) {
  Helper<int> h;
  return Helper<long *>::test (&v) * 1000 + h.get (v) * 10 + Helper<int>::cget (v);
}

// declared in the class only; the out-of-class definition is in one object
// (fmt's format_facet<locale>::id, defined in format-inl.h, which only
// format.cc includes): the other refers to it, one object for both
template <typename T> struct Registry { static int count; };

#ifndef PART_B
template <typename T> int Registry<T>::count = 40;
int registry_count () { return Registry<char>::count; }
int helpers_part_a () { return use_helpers (3); }
template <> int Facet<long>::do_put (int x) const { return x * 10 + Facet<long>::id; }
int bump_id () { return ++Facet<long>::id; }
int facet_part_a () {
  std::locale loc;
  const std::numpunct<char> &np = std::use_facet<std::numpunct<char>> (loc);
  std::ostringstream os;
  os << 1234.5;
  return (std::has_facet<std::numpunct<char>> (loc) ? 100 : 0) + (np.decimal_point () == '.' ? 10 : 0) +
         (os.str () == "1234.5" ? 1 : 0);
}
#else
int facet_part_a ();
int bump_id ();
int helpers_part_a ();
int registry_count ();
int main () {
  std::printf ("%d %d\n", helpers_part_a (), use_helpers (4));
  bump_id ();
  Facet<long>::id += 4;
  Facet<long> f;
  std::printf ("%d %d\n", Facet<long>::id, f.put (3));
  Registry<char>::count += 2;
  std::printf ("%d\n", registry_count ());
  std::locale loc;
  std::printf ("%d %c %d\n", facet_part_a (), std::use_facet<std::numpunct<char>> (loc).thousands_sep () == ',' ? 'y' : 'n',
               (int) std::has_facet<std::numpunct<wchar_t>> (loc));
  return 0;
}
#endif
