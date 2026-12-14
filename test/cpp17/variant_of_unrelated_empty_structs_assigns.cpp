// std::variant's converting assignment asks, for every alternative Ti,
// whether `_Arr<Ti>{{std::declval<T> ()}}` is well-formed: for unrelated
// empty structs that is a substitution failure, not an error (llvm's
// LockFileManager variant<OwnerUnknown, OwnedByUs, OwnedByAnother>)
#include <cstdio>
#include <variant>
struct L {
  struct OU {};
  struct OB {};
  struct OA { int pid; };
  std::variant<OU, OB, OA> Owner;
  int f () { Owner = OB {}; int a = (int) Owner.index (); Owner = OA {7}; return a * 10 + (int) Owner.index (); }
};
template <typename T> T &&dv ();
template <typename T> struct Arr { T x[1]; };
template <typename...> using vd = void;
template <typename T, typename U, typename = void> struct can { enum { v = 0 }; };
template <typename T, typename U> struct can<T, U, vd<decltype (Arr<T> {{dv<U> ()}})>> { enum { v = 1 }; };
int main () {
  L l;
  int a = l.f ();
  int pid = std::get<L::OA> (l.Owner).pid;
  l.Owner = L::OU ();
  printf ("%d %d %d %d %d\n", a, pid, (int) l.Owner.index (), can<L::OU, L::OB>::v, can<L::OB, L::OU>::v);
  return 0;
}
