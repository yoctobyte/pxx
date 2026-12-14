// opt = { a, b } on a std::optional<T> of an aggregate builds a T
// (operator= (_Up &&), _Up = T by default). std::optional's
// `using _Base::_M_get;` and its in_place_t pack constructor made any braced
// list "fit" optional, so operator= (optional &&) won and then had no
// optional to build (cmake.cxx:1562). A using-declaration that is not an
// inheriting constructor stays out, and an inheriting one still counts.
#include <stdio.h>
#include <optional>
#include <string>
struct CV { std::string Type; std::string Value; };
struct B { int x; B (int a, int b) : x (a + b) {} };
struct D : B { using B::B; };
static int take (D d) { return d.x; }
int main () {
  printf ("%d\n", take ({ 2, 3 })); std::optional<CV> o; o = { "X", "y" }; printf ("%s %s\n", o->Type.c_str (), o->Value.c_str ()); }
