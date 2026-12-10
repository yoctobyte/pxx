// equal to g++: std::variant<int, double> constructed from a double and an
// int, its index and std::get (the converting assignment is not there yet)
#include <variant>
#include <stdio.h>
int main () { std::variant <int, double> v (2.5); std::variant <int, double> w = 3; printf ("%zu %zu %g %d\n", v.index (), w.index (), std::get <1> (v), std::get <0> (w)); return 0; }
