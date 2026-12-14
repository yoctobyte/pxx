// template template parameters in packs and given explicitly (cmake's
// cmConditionEvaluator.cxx cmRt2CtSelector<std::less, std::less_equal,
// ...>::eval):
//  - S<Ops...> substituted with the templates Ops is bound to (left the
//    pack, a partial specialization <Comp> had Comp = the pack and
//    `Comp<T> () (a, b)` was "not a function")
//  - a partial specialization <Comp, Ops...> deduces Ops from the rest
//  - sizeof... (Ops)
//  - f<std::less> (a, b): the template given explicitly, T deduced
extern "C" int printf (const char *, ...);
#include <functional>
template <template <typename> class Comp, template <typename> class... Ops>
struct Sel {
  template <typename T> static bool eval (int r, T lhs, T rhs) {
    switch (r) { case 0: return false; case 1: return Comp<T> () (lhs, rhs); default: return Sel<Ops...>::eval (r - 1, lhs, rhs); }
  }
};
template <template <typename> class Comp> struct Sel<Comp> {
  template <typename T> static bool eval (int r, T lhs, T rhs) { return r == 1 && Comp<T> () (lhs, rhs); }
};
template <template <typename> class... Ops> struct S;
template <template <typename> class Comp, template <typename> class... Ops> struct S<Comp, Ops...> {
  static int n () { return 1 + (int) sizeof... (Ops); }
  template <typename T> static bool eval (int r, T a, T b) { return r == 1 ? Comp<T> () (a, b) : S<Ops...>::eval (r - 1, a, b); }
};
template <template <typename> class Comp> struct S<Comp> {
  static int n () { return 1; }
  template <typename T> static bool eval (int, T a, T b) { return Comp<T> () (a, b); }
};
template <template <typename> class Comp, typename T> bool f2 (T a, T b) { return Comp<T> () (a, b); }
int main () {
  double l = 2, r = 3;
  using Five = Sel<std::less, std::less_equal, std::greater, std::greater_equal, std::equal_to>;
  printf ("%d %d %d %d\n", (int) Five::eval (1, l, r), (int) Five::eval (3, l, r), (int) Five::eval (5, l, l), (int) Five::eval (0, l, r));
  printf ("%d %d %d\n", S<std::less>::n (), S<std::less, std::greater>::n (), S<std::less, std::greater, std::equal_to>::n ());
  printf ("%d %d\n", (int) S<std::less, std::greater, std::equal_to>::eval (2, 3, 1), (int) S<std::less, std::greater, std::equal_to>::eval (3, 3, 1));
  printf ("%d %d\n", (int) f2<std::less> (1, 2), (int) f2<std::greater> (1, 2));
  return 0;
}
