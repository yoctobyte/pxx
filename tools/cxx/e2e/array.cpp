#include <stdio.h>
#include <array>
int main() { std::array<int, 4> a = {1, 2, 3, 4}; int s = 0; for (int x : a) s += x; printf("%zu %d\n", a.size(), s); return 0; }
