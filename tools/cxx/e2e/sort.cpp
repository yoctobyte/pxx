#include <stdio.h>
#include <algorithm>
int main() { int a[6] = {5, 2, 9, 1, 7, 3}; std::sort(a, a + 6); for (int x : a) printf("%d ", x); printf("\n"); return 0; }
