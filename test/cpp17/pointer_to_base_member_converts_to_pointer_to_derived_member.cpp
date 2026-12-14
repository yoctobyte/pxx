// A pointer to a member of a base converts to a pointer to a member of
// the derived class ([conv.mem]/2), for overload resolution too. pxx had
// "no viable function" (cmake's cmCMakePkgConfigCommand binds
// &ExtractArguments::SetEnvMode, declared in its base). With the base at
// a nonzero offset, the offset is added: to a data member's offset, and
// to a member function pointer's this adjustment.
#include <stdio.h>
#include <string_view>
#include <type_traits>
struct A { long pad[3]; virtual ~A () {} };
struct B { int x = 3; int f (int a) { return a + x; } };
struct D : A, B { int y = 0; };
struct E : B { };
int takeData (int D::*m, D &d) { return d.*m; }
int takeFn (int (D::*m) (int), D &d) { return (d.*m) (4); }
int takeE (int (E::*m) (int), E &e) { return (e.*m) (5); }

enum class Continue { No, Yes };
template <typename Result> struct Parser {
  int picked = 0;
  template <typename T, typename = std::enable_if_t<!std::is_member_function_pointer<T>::value>>
  Parser &Bind (std::string_view, T) { picked = picked * 10 + 1; return *this; }
  Parser &Bind (std::string_view, Continue (Result::*m) (std::string_view)) {
    Result r; picked = picked * 10 + ((r.*m) ("ab") == Continue::Yes ? 2 : 3); return *this;
  }
};
struct Common { bool Required = false; Continue SetMode (std::string_view v) { return v.size () == 2 ? Continue::Yes : Continue::No; } };
struct Extract : Common { int AllowSys = 0; };

int main () {
  D d; d.x = 10; E e;
  int (D::*p) (int) = &B::f;
  int D::*q = &B::x;
  int B::*nb = nullptr; int D::*nd = nb;
  printf ("%d %d %d %d %d %d\n", takeData (&D::x, d), takeFn (&D::f, d), (d.*p) (1), d.*q, takeE (&E::f, e), nd ? 1 : 0);
  Parser<Extract> ps;
  ps.Bind ("REQUIRED", &Extract::Required).Bind ("MODE", &Extract::SetMode).Bind ("ALLOW", &Extract::AllowSys);
  printf ("%d\n", ps.picked);
  return 0;
}
