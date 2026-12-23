// std::optional, std::variant and reverse iterators as template arguments
#include <cstdio>
#include <iterator>
#include <optional>
#include <string_view>
#include <tuple>
#include <variant>
#include <utility>
template <long N> struct I { static constexpr long v = N; };
#define P(e) printf ("%ld\n", I<(e)>::v)
enum class E { a, b = 7 };
struct Pt { int x, y; constexpr int sum () const { return x + y; } };
constexpr std::optional<int> none, five (5), six = 6;
constexpr std::optional<Pt> pt (Pt { 3, 4 });
constexpr std::optional<E> en { E::b };
constexpr std::optional<std::string_view> sv ("hello");
constexpr std::variant<int, char, Pt> vi (42), vc (std::in_place_index<1>, 'x'), vp (Pt { 5, 6 });
constexpr std::variant<std::monostate, long> vm;
constexpr int opt (int k) { std::optional<int> o, p = k; if (k > 2) o = p; if (k > 4) { o = std::optional<int> (); p = std::optional<int> (9); } return o.value_or (-1) * 100 + (p ? *p : 0) + (o == p); }
constexpr int find (std::string_view s, char c) { auto f = [&] () -> std::optional<int> { for (int i = 0; i < (int) s.size (); i++) if (s[i] == c) return i; return std::nullopt; }; if (auto r = f ()) return *r; return -1; }
constexpr int rev () { int a[] = { 1, 2, 3, 4 }, s = 0; for (auto i = std::rbegin (a); i != std::rend (a); ++i) s = s * 10 + *i; return s; }
constexpr int tup (int k) { std::tuple<int, char, Pt> t (k, 'a', Pt { 1, k }); std::get<0> (t) += 2; return std::get<0> (t) + std::get<2> (t).sum (); }
struct B { int a; bool e; constexpr B () : a (0), e (false) {} constexpr B (int x, int y = 2) : a (x * y), e (true) {} };
struct D : B { using B::B; constexpr bool he () const { return e; } };
constexpr D d1 (5), d2 (3, 4), d0;
int main ()
{
  P (none.has_value ()); P (*five + six.value ()); P (none.value_or (8)); P (pt->sum ()); P (pt.value ().y); P (*en == E::b); P (sv->size ()); P (five == 5); P (none < six); P (none == std::nullopt);
  P (vi.index ()); P (std::get<int> (vi)); P (vc.index ()); P (std::get<1> (vc)); P (std::get<Pt> (vp).sum ()); P (std::holds_alternative<Pt> (vp)); P (std::get_if<int> (&vp) == nullptr); P (vm.index ());
  P (opt (1)); P (opt (3)); P (opt (5)); P (find ("template", 'l')); P (find ("template", 'z')); P (rev ()); P (tup (10));
  P (d1.a); P (d2.a); P (d0.he () * 10 + d1.he ());
  static_assert (five && !none && *six == 6, "");
  int arr[*five + std::get<int> (vi)]; printf ("%zu\n", sizeof arr / sizeof arr[0]);
  return 0;
}
