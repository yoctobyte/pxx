// equal to g++: an unnamed class or enum with a typedef name for linkage
// purposes mangles as that name (std::fpos<__mbstate_t> in a stringbuf
// subclass's vtable links against libstdc++'s seekpos)
#include <sstream>
#include <stdio.h>
typedef struct { int a; } anon_t;
typedef enum { E0, E1 } anon_e;
struct S { virtual int h (anon_t m, anon_e e) { return m.a + e; } };
int call (S *s) { anon_t m = { 4 }; return s->h (m, E1); }
struct B : std::stringbuf { };
int main () { S s; B b; std::ostream o (&b); o << "q" << 5; printf ("%d %s\n", call (&s), b.str ().c_str ()); return 0; }
