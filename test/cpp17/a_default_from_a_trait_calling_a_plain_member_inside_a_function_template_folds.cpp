// Model<U, R, Has = HI<R>::Value> named inside a function template, the trait's
// value sizeof (f (0)) == 1 with f a non-template static member: sema never
// typed that operand (it names no parameter), the default did not fold, and
// Has had no value ("Has was not declared").
#include <cstdio>
template <typename R> struct HI { static char f(int); static constexpr bool Value = sizeof(f(0)) == 1; };
template <typename U, typename R, bool Has = HI<R>::Value> struct Model { int has() { return Has ? 7 : 3; } };
struct IR {}; struct A { char c; };
template <typename R> int viaf() { Model<IR, R> m; return m.has(); }
int main() { std::printf("%d\n", viaf<A>()); }
