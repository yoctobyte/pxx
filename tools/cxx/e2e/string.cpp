#include <stdio.h>
#include <string>
int main() { std::string s = "hello"; s += " world"; printf("%s %zu\n", s.c_str(), s.size()); return 0; }
