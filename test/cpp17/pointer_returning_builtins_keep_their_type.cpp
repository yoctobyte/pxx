// Builtins that return a pointer (or a non-int) have that type in C++
// sema. libstdc++ 15's std::find on char pointers keeps
// `auto __p1 = __builtin_memchr (...)`; the builtin defaulted to int, the
// address was cut to 32 bits, and ninja's SplitStringPiece crashed.
#include <algorithm>
#include <string>
#include <vector>
#include <stdio.h>
#include <string.h>
int main () {
  std::vector<char> big (100000, 'x');
  big[77777] = ':';
  const char *b = big.data (), *e = b + big.size ();
  const char *p = std::find (b, e, ':');
  const char *q = std::find (p + 1, e, ':');
  std::string s ("a:b:c");
  auto r = std::find (s.c_str (), s.c_str () + s.size (), 'c');
  auto m = __builtin_memchr (b, ':', big.size ());
  auto c = __builtin_strchr (s.c_str (), 'b');
  char buf[8];
  auto d = __builtin_memcpy (buf, "hey", 4);
  auto w = __builtin_bswap32 (0x11223344u);
  printf ("%td %d %td %td %td %d %s %x %d\n", p - b, q == e, r - s.c_str (), (const char *) m - b,
          c - s.c_str (), d == (void *) buf, buf, w, (int) sizeof (w));
}
