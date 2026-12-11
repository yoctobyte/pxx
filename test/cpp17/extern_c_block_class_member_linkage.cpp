// equal to g++: a class member declared in an extern "C" block keeps C++ linkage
// ([dcl.link]/5). libcpp's internal.h is extern "C"; _cpp_trigraph_map_s's constexpr
// constructor got the bare name for C1 and C2, and C1's call of C2 recursed forever.
#include <stdio.h>
extern "C" {
extern const struct tms {
  unsigned char map[256];
  constexpr tms ();
} tmd;
int helper (const struct tms *p) { return p->map[61]; }
}
#define tmap tmd.map
constexpr tms::tms () : map {} { map['='] = '#'; map[')'] = ']'; }
constexpr tms tmd;
int main () { printf ("%d\n", helper (&tmd)); printf ("%c %c %d\n", tmap['='], tmap[')'], tmap['a']); return 0; }
