// noexcept (expr): evaluated per instance, with the class complete; the
// is_nothrow traits of user-written members; and what libstdc++ chooses by them
#include <cstdio>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
struct K { K () noexcept {} K (const K &) {} K &operator= (const K &) { return *this; } explicit K (int) noexcept {} };
struct N { N () noexcept {} N (const N &) noexcept {} N &operator= (const N &) noexcept { return *this; } explicit N (int) {} };
struct Mv { Mv () {} Mv (Mv &&) noexcept {} Mv (const Mv &) {} Mv &operator= (Mv &&) noexcept { return *this; } };
struct WK { K k; int i; };
struct WN { N n; int i; };
struct DW : N { WN w[2]; };
#define P(...) std::printf ("%d", (int) (__VA_ARGS__))
#define NL std::printf ("  %d\n", __LINE__)
template <class T> void traits ()
{
  P (std::is_nothrow_default_constructible<T>::value); P (std::is_nothrow_copy_constructible<T>::value);
  P (std::is_nothrow_move_constructible<T>::value); P (std::is_nothrow_copy_assignable<T>::value);
  P (std::is_nothrow_move_assignable<T>::value); P (std::is_nothrow_constructible<T, int>::value);
  P (std::is_nothrow_destructible<T>::value); P (std::is_nothrow_swappable<T>::value);
  P (noexcept (T (std::declval<const T &> ()))); P (noexcept (T (std::declval<T> ())));
  P (std::is_same<decltype (std::move_if_noexcept (std::declval<T &> ())), T &&>::value);
  std::printf (" ");
}
// the condition names members declared later, parameters, and this class's
template <class T> struct C
{
  void a () noexcept (later<T> ()) {}
  void b () noexcept (flag && sizeof (T) > 0) {}
  void c (T &x) noexcept (noexcept (T (x))) {}
  template <class U> void d (U &&u) noexcept (std::is_nothrow_constructible<T, U>::value);
  template <class... A> static void e (A &&...x) noexcept ((std::is_nothrow_copy_constructible<A>::value && ...)) {}
  friend void f (C &x, C &y) noexcept (noexcept (x.a ())) {}
  C () noexcept (std::is_nothrow_copy_constructible<T>::value) {}
  C (const C &) noexcept (flag) {}
  template <class V> static constexpr bool later () { return std::is_nothrow_copy_constructible<V>::value; }
  static constexpr bool flag = std::is_nothrow_copy_assignable<T>::value;
};
template <class T> template <class U> void C<T>::d (U &&u) noexcept (std::is_nothrow_constructible<T, U>::value) {}
template <class T> void members ()
{
  C<T> x; T t;
  P (noexcept (x.a ())); P (noexcept (x.b ())); P (noexcept (x.c (t))); P (noexcept (x.d (1))); P (noexcept (x.d (t)));
  P (noexcept (C<T>::e (t, t))); P (noexcept (C<T>::e (t, K ()))); P (noexcept (C<T>::e ())); P (noexcept (f (x, x)));
  P (noexcept (C<T> ())); P (noexcept (C<T> (x))); P (std::is_nothrow_copy_constructible<C<T>>::value);
  std::printf (" ");
}
constexpr int three = 3;
void plain1 () noexcept (three == 3) {}
void plain2 () noexcept (three == 4) {}
void plain3 (K k) noexcept (noexcept (K (k))) {}
template <class T> void ptr (T) noexcept (sizeof (T) == 4) {}
template <> void ptr<long> (long) noexcept (three == 4) {}
template <> void ptr<short> (short) noexcept (three == 5) {}
template <class T, bool B = noexcept (std::declval<T &> ().c (1))> int pick (int) { return B; }
template <class T> int pick (...) { return 2; }
struct H1 { void c (int) noexcept (three > 2); }; struct H2 { void c (int) noexcept (three < 2); }; struct H3 {};
int until = -1;
struct Th { int id; explicit Th (int i) noexcept : id (i) {} Th (const Th &o) : id (o.id) { if (until == 0) throw std::runtime_error ("copy"); if (until > 0) --until; } };
template <class T> void grow ()
{
  std::vector<T> v; v.reserve (2); v.emplace_back (1); v.emplace_back (2);
  T extra (3);
  for (int k = 0; k < 4; k++) {
    until = k;
    try { v.push_back (extra); std::printf ("grown %zu ", v.size ()); }
    catch (const std::runtime_error &) { std::printf ("caught %d %zu ", k, v.size ()); }
  }
  until = -1;
}
int main ()
{
  traits<K> (); traits<N> (); traits<Mv> (); traits<WK> (); traits<WN> (); traits<DW> (); NL;
  traits<std::pair<K, int>> (); traits<std::pair<N, int>> (); traits<std::pair<Mv, N>> (); NL;
  traits<std::tuple<K, int>> (); traits<std::tuple<N, int>> (); traits<std::tuple<Mv, N>> (); NL;
  traits<std::optional<K>> (); traits<std::optional<N>> (); traits<std::optional<Mv>> (); NL;
  traits<std::variant<K, int>> (); traits<std::variant<N, int>> (); traits<std::variant<Mv, N>> (); NL;
  traits<std::string> (); traits<std::vector<K>> (); traits<std::map<int, K>> (); traits<std::shared_ptr<K>> (); NL;
  members<K> (); members<N> (); NL;
  P (noexcept (plain1 ())); P (noexcept (plain2 ())); P (noexcept (plain3 (K ()))); P (noexcept (ptr (1))); P (noexcept (ptr ('c')));
  P (noexcept (ptr (1L))); P (noexcept (ptr ((short) 1))); P (pick<H1> (0)); P (pick<H2> (0)); P (pick<H3> (0)); NL;
  K k1, k2; N n1, n2; std::pair<K, int> pk; std::tuple<N, int> tn;
  P (noexcept (std::swap (k1, k2))); P (noexcept (std::swap (n1, n2))); P (noexcept (pk.swap (pk))); P (noexcept (swap (tn, tn)));
  P (noexcept (std::exchange (n1, n2))); P (noexcept (std::invoke_result_t<int (*) (int) noexcept, int> ()));
  P (std::is_nothrow_invocable<void (*) (K &), K &>::value); P (std::is_nothrow_invocable<void (*) (K &) noexcept, K &>::value); NL;
  grow<Th> (); NL;
}
