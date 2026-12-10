// T () of a class with no constructor to run value-initializes: zeroed.
// std::list's _List_node_header::_M_init assigns _List_size () to its
// _List_size base; the temporary was left uninitialized, so size () was
// garbage (and the base-reference cast had hidden it by storing over _M_next).
#include <stdio.h>
#include <list>
struct Z { long a; int b; };
int main() { Z z{5, 6}; z = Z(); std::list<int> l; l.push_back(1); l.push_back(2); l.push_front(0);
  printf("%ld %d %zu\n", z.a, z.b, l.size()); }
