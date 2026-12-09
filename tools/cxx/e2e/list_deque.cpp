#include <stdio.h>
#include <list>
#include <deque>
int main() { std::list<int> l = {1, 2, 3}; std::deque<int> d; for (int x : l) d.push_front(x); printf("%d %zu\n", d.front(), d.size()); return 0; }
