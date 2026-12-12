// std::variant construction, destruction and std::visit, and the template
// gaps they hit:
//   a pack expansion nested in an outer one's element (decltype(f(Ts...))
//     substituted per element of `static_cast<V>(xs)...`);
//   partial ordering with a value pack (seq<I...>);
//   explicit arguments filling a leading pack, the next parameter deduced;
//   decltype of a local `auto` in a template body (is_invocable_v);
//   a generic lambda called inside a template body;
//   a constexpr local initialized from an integral_constant parameter.
#include <variant>
#include <string>
#include <stdio.h>
#include <type_traits>
#include <utility>

struct P {
  void operator() (int x) const { printf ("i%d ", x); }
  void operator() (double x) const { printf ("d%g ", x); }
  void operator() (const std::string &s) const { printf ("s%s ", s.c_str ()); }
};

template <typename T> T &as (T &x) { return x; }
template <typename... Ts> int nested (Ts &&... xs)
{
  using V = decltype (as (std::declval<Ts &> ()...));
  return (int) sizeof... (Ts) * 10 + (int) (sizeof (static_cast<V> (xs)) + ...);
}

template <typename T, unsigned long... D> struct MA;
template <typename A, typename I> struct G;
template <unsigned long... I> struct seq {};
template <typename R, typename V, unsigned long... D, typename... Vs, unsigned long... I>
struct G<MA<R (*) (V, Vs...), D...>, seq<I...>> { static int which () { return 1; } };
template <typename R, typename V, typename... Vs, unsigned long... I>
struct G<MA<R (*) (V, Vs...)>, seq<I...>> { static int which () { return 2; } };

template <typename... T, typename U> int lead (U &&) { return (int) sizeof... (T) * 10 + (int) sizeof (U); }

template <typename T> int invocable ()
{
  auto l = [] (auto &&m) { (void) m; };
  auto k = [] (int &m) { (void) m; };
  return std::is_invocable_v<decltype (l), int &> * 10 + std::is_invocable_v<decltype (k), int &>;
}

template <typename T> int generic_call ()
{
  int x = 3;
  auto a = [] (auto m) { return m + 1; };
  auto b = [] (auto &m) { return m * 2; };
  auto c = [] (const auto &m) { return m - 1; };
  return a (x) * 100 + b (x) * 10 + c (x);
}

template <unsigned long N> struct T2 { using type = int; };
template <> struct T2<1> { using type = double; };
template <unsigned long N> int from_ic (std::integral_constant<unsigned long, N> idx)
{
  constexpr unsigned long j = idx;
  using Tj = typename T2<j>::type;
  if constexpr (std::is_same_v<Tj, int>) return 1; else return 2;
}

int main ()
{
  std::variant<int, double> c (2.5);
  std::visit (P (), c);
  c = 7;
  std::visit (P (), c);
  std::variant<int, std::string> v = 5;
  std::variant<int, std::string> w = std::string ("hi");
  std::visit (P (), v);
  std::visit (P (), w);
  printf ("| %zu %zu %d %s\n", v.index (), w.index (), std::get<0> (v), std::get<1> (w).c_str ());
  std::variant<int, long> p = 5, q = 6L;
  q = p;
  printf ("%zu %d\n", q.index (), (int) std::get<0> (q));
  long l = 0;
  printf ("%d %d %d %d\n", nested (l), G<MA<void (*) (int &&, long &)>, seq<0>>::which (), lead<int, int> ('c'), lead<> (l));
  printf ("%d %d %d %d\n", invocable<int> (), generic_call<int> (),
          from_ic (std::integral_constant<unsigned long, 0> ()), from_ic (std::integral_constant<unsigned long, 1> ()));
  return 0;
}
