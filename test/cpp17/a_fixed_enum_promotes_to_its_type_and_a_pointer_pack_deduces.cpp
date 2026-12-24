// Two overload gaps llvm's IR headers hit:
// - an enumerator of an enum with a fixed underlying type promotes to
//   that type ([conv.prom]/4), better than the bool conversion:
//   GEPNoWrapFlags (NUSWFlag) took neither GEPNoWrapFlags (unsigned) nor
//   (bool) ("ambiguous"), the enum read as int;
// - a function parameter pack whose pattern is a pointer (`Tys *...
//   elts`) deduces each element: StructType::get (Type *, Tys *...) had
//   no viable candidate.
#include <cstdio>
#include <type_traits>
struct G {
  enum : unsigned { A = 1, B = 2 };
  unsigned F;
  G(unsigned f) : F(f) {}
  G(bool b) : F(b ? 7 : 0) {}
  static G b() { return G(B); }
  static G ab() { return G(A | B); }
};
enum E : unsigned { EA = 1, EB = 4 };
template <typename T, typename... Ts> struct are_base_of { static const bool value = true; };
template <typename T, typename U, typename... Ts> struct are_base_of<T, U, Ts...> {
  static const bool value = std::is_base_of<T, U>::value && are_base_of<T, Ts...>::value; };
struct Type { int k; };
struct PtrT : Type {};
struct S {
  static int get(int ctx, bool packed = false) { return 100; }
  template <class... Tys>
  static std::enable_if_t<are_base_of<Type, Tys...>::value, int> get(Type *e, Tys *... es) { return 1 + sizeof...(es); }
};
template <class... Tys> int h2(Tys *... es) { return sizeof...(es); }
template <class... Tys> int h3(const Tys &... es) { return sizeof...(es); }
int main() {
  Type a, b; PtrT p;
  std::printf("%u %u %u %d %d %d %d\n", G::b().F, G::ab().F, G(EB).F, S::get(&a, &b, &p), S::get(&a),
              h2(&a, &p), h3(a, p, 1));
}
