// gcc's older trait spellings, still in libstdc++ (stl_tempbuf.h's
// __uninitialized_construct_buf_dispatch<__has_trivial_constructor(_Tp)>,
// on std::stable_sort's path): pxx did not evaluate them, and the
// unfolded argument was mangled as `?`, breaking the emitted C.
#include <cstdio>
#include <string>
struct A { int x; };
struct B { B () {} };
struct C { C (const C &) {} C () = default; };
struct D { D &operator= (const D &) { return *this; } };
int main () {
  printf ("%d%d%d%d %d%d%d%d %d%d%d%d %d%d\n",
    __has_trivial_constructor (A), __has_trivial_constructor (B), __has_trivial_constructor (C), __has_trivial_constructor (std::string),
    __has_trivial_copy (A), __has_trivial_copy (B), __has_trivial_copy (C), __has_trivial_copy (std::string),
    __has_trivial_assign (A), __has_trivial_assign (D), __has_trivial_assign (int), __has_trivial_assign (std::string),
    __has_nothrow_constructor (A), __has_nothrow_copy (int));
}
