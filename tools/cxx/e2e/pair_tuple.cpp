#include <stdio.h>
#include <utility>
#include <tuple>
int main() { std::pair<int, double> p(1, 2.5); auto t = std::make_tuple(3, 'x', 4L);
  printf("%d %.1f %d %c %ld\n", p.first, p.second, std::get<0>(t), std::get<1>(t), std::get<2>(t)); return 0; }
