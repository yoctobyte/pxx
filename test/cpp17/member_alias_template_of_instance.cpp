// equal to g++: a member alias template named through an existing class template
// instance (variant<int, double>::__to_type<1>) is a type; the instance's clone of
// the member template was not recognized as one. private is opened to reach it.
#include <type_traits>
#include <utility>
#define private public
#include <variant>
#undef private
#include <stdio.h>
using VT = std::variant <int, double>;
int main () { VT::__to_type <1> x = 2.5; printf ("%g\n", x); std::is_same <VT::__to_type <1>, double> s; printf ("%d\n", (int) s.value); return 0; }
