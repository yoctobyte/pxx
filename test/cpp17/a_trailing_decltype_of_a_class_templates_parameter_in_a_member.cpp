// decltype (N) of a class template's parameter in a member's trailing
// return type or a member declaration: looked up from the pattern scope,
// where N is the parameter (`N` is not a value when the instance scope
// was used; auto_non_type_template_parameter_takes_argument_type).
#include <cstdio>
template <auto N> struct K { auto get () const -> decltype (N) { return N; } decltype (N) w = N; };
template <typename T, int M> struct L { T v; auto get () const -> decltype (v + M) { return v + M; } };
int main () { K<'c'> k; L<long, 3> l {4}; std::printf ("%c %d %d\n", k.get (), (int) sizeof (k.get ()), (int) (l.get () + sizeof (l.get ()))); }
