// equal to g++: a user-defined conversion through one converting constructor
// template ranks K && over const K & ([over.ics.rank]/3.3; std::pair<unsigned,
// int> to map key pair<unsigned, unsigned>, gcc auto-profile.cc:677)
#include <utility>
#include <stdio.h>
typedef std::pair <unsigned, unsigned> K;
int f (const K &) { return 1; }
int f (K &&) { return 2; }
int main () { int n = 2; printf ("%d %d\n", f (std::make_pair (1u, n)), f (std::make_pair (1u, 2u))); return 0; }
