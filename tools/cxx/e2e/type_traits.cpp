#include <stdio.h>
#include <type_traits>
template <class T> static const char *k() { return std::is_integral_v<T> ? "int" : std::is_floating_point_v<T> ? "float" : "other"; }
int main() { printf("%s %s %s\n", k<long>(), k<double>(), k<char *>()); return 0; }
