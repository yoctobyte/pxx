#include <stdio.h>
#include <memory>
int main() { auto p = std::make_shared<int>(7); auto q = p; printf("%d %ld\n", *q, p.use_count()); return 0; }
