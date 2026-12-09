#include <stdio.h>
#include <string_view>
int main() { std::string_view v = "abcdef"; auto w = v.substr(2, 3); printf("%zu %.*s\n", v.size(), (int)w.size(), w.data()); return 0; }
