#include <stdio.h>
#include <map>
int main() { std::map<int, int> m; m[3] = 30; m[1] = 10; m[2] = 20; for (auto &kv : m) printf("%d=%d ", kv.first, kv.second); printf("\n"); return 0; }
