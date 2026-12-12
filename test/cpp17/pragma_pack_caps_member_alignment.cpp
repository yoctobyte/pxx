// SPDX-License-Identifier: MPL-2.0
// `#pragma pack` in C++: pack(N), push/pop and pack() reset cap member alignment
// (struct, union, template instance), as g++ does. bug-cxx17-pragma-pack-is-a-syntax-error
#include <stdio.h>
#include <stddef.h>
struct D { char a; int b; double c; };
#pragma pack(push, 1)
struct P1 { char a; int b; double c; };
#pragma pack(push, 2)
struct P2 { char a; int b; double c; };
#pragma pack(pop)
struct P1b { char a; long b; };
union U1 { char a; double d; };
#pragma pack(pop)
#pragma pack(push)
#pragma pack()
struct Dflt { char a; int b; };
#pragma pack(pop)
template <class T> struct Tp { char a; T b; };
int main ()
{
  printf ("D %zu %zu %zu\n", sizeof (D), offsetof (D, b), offsetof (D, c));
  printf ("P1 %zu %zu %zu\n", sizeof (P1), offsetof (P1, b), offsetof (P1, c));
  printf ("P2 %zu %zu %zu\n", sizeof (P2), offsetof (P2, b), offsetof (P2, c));
  printf ("P1b %zu %zu\n", sizeof (P1b), offsetof (P1b, b));
  printf ("U1 %zu %zu\n", sizeof (U1), alignof (U1));
  printf ("Dflt %zu %zu\n", sizeof (Dflt), offsetof (Dflt, b));
  printf ("Tp %zu\n", sizeof (Tp<int>));
  P1 p; p.a = 1; p.b = 0x12345678; p.c = 2.5;
  printf ("vals %d %x %g\n", p.a, p.b, p.c);
  return 0;
}
