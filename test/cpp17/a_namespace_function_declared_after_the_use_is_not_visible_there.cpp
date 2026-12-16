// Unqualified lookup from a function body sees only the namespace
// functions declared before the use ([basic.lookup.unqual]). t1, in an
// unnamed namespace, calls hv (42): the unnamed namespace's hv (D) comes
// later, so lookup goes on outward and finds a::hv (int) through the
// using-directive. pxx analyses bodies after the whole file and found the
// later hv (D) alone, which hides a::hv: "no viable function". A function
// declared before the use and defined after it stays one entity (cs).
// llvm HashingTest's hash_value (42) and the later hash_value
// (HashableDummy); nlohmann's concat_length.
#include <cstdio>
namespace a { int hv (int) { return 1; } }
using namespace a;
namespace {
int t1 () { return hv (42); }
struct D { int v; };
int hv (D) { return 2; }
int t2 () { return hv (D {3}); }
}
template <class... A> int cs (const char *, const A &... r);
inline int cs () { return 0; }
template <class... A> int cs (char, const A &... r) { return 1 + cs (r...); }
template <class... A> int cs (const char *, const A &... r) { return 10 + cs (r...); }
void p (long);
int q () { p (3); return 0; }
void p (long) { std::printf ("long\n"); }
int main () { q (); std::printf ("%d %d %d\n", t1 (), t2 (), cs ('a', "b", 'c')); }
