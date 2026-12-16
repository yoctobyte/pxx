// A decltype resolved while twenty others are being resolved around it
// still gets its type. pxx gave up past twelve nested decltypes and kept
// the unresolved type, and std::declval<S &>, first met that deep, kept it
// for good: every later `std::declval<S &> ().append (...)` failed. With
// nlohmann/json, basic_json's conversion operator probes get<V>, which goes
// through has_from_json, from_json and std::string's constructors, so
// concat_into had no viable candidate (json::parse, dump of an object).
#include <cstdio>
#include <string>
#include <type_traits>
#include <utility>

namespace dn {
// each level's member type is a decltype that needs the level below it, so
// the decltypes nest twenty deep; the innermost one names std::declval<S &>
// for the first time
template <int N, class S> struct deep {
  using type = decltype (std::declval<typename deep<N - 1, S>::type> ());
};
template <class S> struct deep<0, S> {
  using type = decltype (std::declval<S &> ());
};
using t20 = deep<20, std::string>::type;

template <class S, class A, class = decltype (std::declval<S &> ().append (std::declval<A &&> ()))>
int append_all (S &s, A &&a) { s.append (std::forward<A> (a)); return 1; }

int run () {
  std::string s = "ab";
  int k = append_all (s, std::string ("cd"));
  std::printf ("%d %s %d\n", k, s.c_str (), (int) std::is_same<t20, std::string &>::value);
  return 0;
}
}

int main () { return dn::run (); }
