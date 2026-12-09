// equal to g++: a deleted overload is never selected silently; in a
// SFINAE probe (decltype(f(T()), 1) with f(double) = delete) selecting it
// is a substitution failure
#include <stdio.h>
struct A { int v; A(int x) : v(x) { } A(double) = delete; };
void f(int) { }
void f(double) = delete;
template <class T> auto probe(int) -> decltype(f(T()), 1) { return 1; }
template <class T> int probe(...) { return 0; }
int main() { A a(3); f(2); printf("%d %d %d\n", a.v, probe<int>(0), probe<double>(0)); return 0; }
