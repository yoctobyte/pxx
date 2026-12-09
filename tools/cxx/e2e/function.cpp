#include <stdio.h>
#include <functional>
int main() { int k = 3; std::function<int(int)> f = [k](int x) { return x * k; }; printf("%d\n", f(5)); return 0; }
