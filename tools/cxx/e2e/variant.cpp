#include <stdio.h>
#include <variant>
int main() { std::variant<int, double> v = 2.5; printf("%zu ", v.index()); v = 4; printf("%zu %d\n", v.index(), std::get<int>(v)); return 0; }
