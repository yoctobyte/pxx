// equal to g++: NULL (GNU __null) converts to std::nullptr_t, so unique_ptr != NULL works
// (gcc c-family/name-hint.h's operator bool).
#include <memory>
#include <stdio.h>
struct dd { virtual ~dd () {} };
struct nh { const char *s; std::unique_ptr <dd> d; operator bool () const { return (s != NULL || d != NULL); } };
int main () { nh a; a.s = 0; nh b; b.s = "x"; printf ("%d %d %d\n", (bool) a, (bool) b, a.d == NULL); return 0; }
