#include <stdio.h>
#include <set>
int main() { std::set<int> s = {4, 1, 3, 1}; for (int x : s) printf("%d ", x); printf("%zu\n", s.size()); return 0; }
