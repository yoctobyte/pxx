// T () where a base or member makes T's implicit default constructor deleted
// is ill-formed, so a SFINAE probe fails (fmt ranges-test container_adaptor:
// is_formattable<std::stack<unformattable>> was true)
#include <cstdio>
#include <type_traits>
struct B { B () = delete; int f () const { return 1; } };
struct D : B { };
struct M { B b; int f () const { return 2; } };
struct OK { int f () const { return 3; } };
template <typename T> auto has (T *) -> decltype (T ().f (), std::true_type ());
template <typename T> auto has (...) -> std::false_type;
int main () { std::printf ("%d %d %d %d\n", (int) decltype (has<B> (nullptr))::value, (int) decltype (has<D> (nullptr))::value, (int) decltype (has<M> (nullptr))::value, (int) decltype (has<OK> (nullptr))::value); }
