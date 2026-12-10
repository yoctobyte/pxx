// A braced default argument initializes its parameter (copy-list-init):
// gcc c-parser's `attr_state = {}` was "no constructor of attr_state takes
// <none>".
#include <stdio.h>
#include <vector>
struct st { bool m; };
static int f (int a, st = {});
static int f (int a, st s) { return a + s.m; }
static int g (std::vector<int> v = {1, 2, 3}, const st &r = {true}) { return (int)v.size () * 10 + r.m; }
int main () { st t {true}; printf ("%d %d %d %d\n", f (3), f (3, t), g (), f (1)); }
