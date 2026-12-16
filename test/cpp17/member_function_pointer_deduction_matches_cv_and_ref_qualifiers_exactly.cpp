#include <cstdio>
struct E { int getInfo() const { return 7; } int r() const & { return 8; } int rr() && { return 9; } };
template <class C, class T, class M> int P(T (C::*)() const, const M &) { return 1; }
template <class C, class T, class M> int P(T (C::*)() const &, const M &) { return 2; }
template <class C, class T> int Q(T (C::*)() &&) { return 3; }
template <class C, class T> int Q(T (C::*)() const) { return 4; }
int main() { std::printf("%d %d %d %d\n", P(&E::getInfo, 0), P(&E::r, 0), Q(&E::rr), Q(&E::getInfo)); }
