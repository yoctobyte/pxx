// `std::string do_grouping () const override` in a class of the user's
// mangles with [abi:cxx11] (from the return type); the base's in
// std::__cxx11::numpunct<char> does not, the namespace already being tagged.
// pxx's overriding key included the tags, so the override took a new vtable
// slot: libstdc++'s grouping () (in the library, an extern template) called
// the base's, and fmt's localized numbers lost their digit grouping
// (xchar-test locale_test.*).
#include <cstdio>
#include <locale>
#include <string>

struct Plain : std::numpunct<char> {
  std::string call () const { return do_grouping (); }
 protected:
  std::string do_grouping () const override { return "\03"; }
  char do_thousands_sep () const override { return '~'; }
};

template <typename C> struct Punct : std::numpunct<C> {
 protected:
  C do_decimal_point () const override { return '?'; }
  std::string do_grouping () const override { return "\03\02"; }
  C do_thousands_sep () const override { return ','; }
  std::basic_string<C> do_truename () const override { return std::basic_string<C> (2, C ('y')); }
};

int main () {
  Plain p;
  const std::numpunct<char> &bp = p;
  std::printf ("%zu %zu %c\n", p.call ().size (), bp.grouping ().size (), bp.thousands_sep ());
  auto loc = std::locale (std::locale (), new Punct<char> ());
  const auto &np = std::use_facet<std::numpunct<char>> (loc);
  std::string g = np.grouping ();
  std::printf ("%c %c %zu %d %d %s\n", np.decimal_point (), np.thousands_sep (), g.size (), g.empty () ? -1 : g[0],
               g.size () > 1 ? g[1] : -1, np.truename ().c_str ());
  auto wloc = std::locale (std::locale (), new Punct<wchar_t> ());
  const auto &wnp = std::use_facet<std::numpunct<wchar_t>> (wloc);
  std::printf ("%zu %d %zu\n", wnp.grouping ().size (), (int) wnp.thousands_sep (), wnp.truename ().size ());
  return 0;
}
