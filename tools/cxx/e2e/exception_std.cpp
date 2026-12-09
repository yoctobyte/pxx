#include <stdio.h>
#include <vector>
#include <stdexcept>
int main() { std::vector<int> v(3); try { v.at(5); } catch (const std::out_of_range &e) { printf("oor\n"); } return 0; }
