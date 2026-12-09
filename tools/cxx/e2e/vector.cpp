#include <stdio.h>
#include <vector>
int main() { std::vector<int> v; for (int i = 0; i < 5; i++) v.push_back(i * i); int s = 0; for (int x : v) s += x;
  printf("%zu %d\n", v.size(), s); return 0; }
