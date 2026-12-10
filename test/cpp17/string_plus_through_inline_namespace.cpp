// equal to g++: std::string + const char * is std::operator+, found through
// the inline namespace std::__cxx11 that basic_string lives in; a conversion
// function to a class (operator basic_string_view) never feeds a built-in operator
#include <stdio.h>
#include <string>
struct L { std::string n; L () {} L (std::string s) : n (s) {} };
struct C { std::string input; L lock; void f () { lock = L (input + ".lock"); } };
int main () { C c; c.input = "abc"; c.f (); std::string t = c.input + ".x"; printf ("%s %s\n", c.lock.n.c_str (), t.c_str ()); return 0; }
