#include <stdio.h>
#include <unordered_map>
int main() { std::unordered_map<int, int> m; for (int i = 0; i < 10; i++) m[i] = i * i; printf("%zu %d\n", m.size(), m[7]); return 0; }
