// `decltype (x)::name` as a template argument, written with no typename,
// is whatever the class declares: a value when name is a static data
// member or an enumerator, a type when it is a type member.
// pxx took it for a type always: T2<decltype (idx)::value> never folded
// (every call chose the primary, std::variant's copy-assignment visitor
// with it), while decltype (v)::value_type must stay a type.
#include <cstdio>
#include <map>
#include <type_traits>
#include <vector>

template <unsigned long N> struct T2 { using type = int; };
template <> struct T2<1> { using type = double; };
template <> struct T2<2> { using type = char; };

struct E { enum { value = 1 }; };

// a value, through a function template's parameter
template <typename I> int fr (I idx) { return (int) sizeof (typename T2<decltype (idx)::value>::type); }
// through a member template
struct S { template <typename I> int op (I idx) { return (int) sizeof (typename T2<decltype (idx)::value>::type); } };
// an enumerator
template <typename I> int fe (I idx) { return (int) sizeof (typename T2<decltype (idx)::value>::type); }

// a type, in a template
template <typename V> int tsum (const V &v) {
  std::vector<typename V::value_type> w (v.begin (), v.end ());
  int s = 0;
  for (auto x : w) s += (int) x;
  return s;
}

int main () {
  using z = std::integral_constant<unsigned long, 0>;
  using o = std::integral_constant<unsigned long, 1>;
  using t = std::integral_constant<unsigned long, 2>;
  S s;
  // generic lambdas, in and out of a template body
  auto f = [] (auto idx) { return (int) sizeof (typename T2<decltype (idx)::value>::type); };
  // a type in plain code: no typename needed, decltype (v) is not dependent
  std::vector<int> v { 1, 2, 3 };
  std::vector<decltype (v)::value_type> w (v);
  std::map<decltype (v)::size_type, int> m;
  m[2] = 5;
  printf ("%d %d %d | %d %d | %d | %d %d %d | %d %d %d\n",
          fr (z ()), fr (o ()), fr (t ()), s.op (z ()), s.op (o ()), fe (E ()),
          f (z ()), f (o ()), f (t ()), (int) w.size (), m[2], tsum (v));
  return 0;
}
