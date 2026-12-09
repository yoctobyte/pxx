#include <stdio.h>
#include <sstream>
#include <string>
int main() { std::ostringstream o; o << "x" << 7; std::string s = o.str(); printf("%s\n", s.c_str()); return 0; }
