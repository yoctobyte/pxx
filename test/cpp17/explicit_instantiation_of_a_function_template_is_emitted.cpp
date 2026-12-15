// explicit instantiation definitions of function templates whose
// signature names class template specializations (cmake's
// cmDurationTo<unsigned> in cmDuration.cxx, and cmExportFileGenerator's
// SetImportLinkProperty<std::string> / <cmLinkItem>):
//  - `template int f<int> (const Du<double> &)` emitted nothing: the
//    pattern's parameter was the template-id Du<double>, the target's the
//    class instance, and deduction from the declared type compared them
//    as handles;
//  - `std::vector<T> const &` in a function template's signature mangles
//    with its default argument under T, St6vectorIT_SaIS0_EE: pxx wrote
//    St6vectorIT_E, so even an emitted instance was not the symbol other
//    units call.
// The cx17_mangei block compares namespace mx's _Z names with g++'s; the
// program also runs.
#include <cstdio>
#include <map>
#include <string>
#include <vector>
namespace mx {
template <class R> struct Du { R r; };
template <typename T> T f (const Du<double> &d) { return (T) d.r; }
template int f<int> (const Du<double> &);
template unsigned f<unsigned> (const Du<double> &);

struct G {
  using PropMap = std::map<std::string, std::string>;
  enum Names { yes, no };
  template <typename T>
  void set (std::string const &suffix, std::vector<T> const &entries, PropMap &props, Names n);
};
template <typename T>
void G::set (std::string const &suffix, std::vector<T> const &entries, PropMap &props, Names n)
{
  props[suffix] = std::to_string (entries.size () + (int) n);
}
template void G::set<std::string> (std::string const &, std::vector<std::string> const &, PropMap &, Names);
template void G::set<int> (std::string const &, std::vector<int> const &, PropMap &, Names);

template <typename K, typename V>
int count (const std::map<K, V> &m, const std::vector<std::vector<K>> &keys) { return (int) (m.size () + keys.size ()); }
template int count<int, char> (const std::map<int, char> &, const std::vector<std::vector<int>> &);
}

int main () {
  mx::Du<double> d {7.9};
  mx::G g;
  mx::G::PropMap p;
  g.set<std::string> ("a", {"x", "y"}, p, mx::G::no);
  g.set<int> ("b", {1, 2, 3}, p, mx::G::yes);
  std::map<int, char> m {{1, 'a'}};
  std::printf ("%d %u %s %s %d\n", mx::f<int> (d), mx::f<unsigned> (d), p["a"].c_str (), p["b"].c_str (),
               mx::count<int, char> (m, {{1}, {2}}));
  return 0;
}
