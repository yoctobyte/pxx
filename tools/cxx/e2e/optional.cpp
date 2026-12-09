#include <stdio.h>
#include <optional>
static std::optional<int> half(int x) { if (x % 2) return std::nullopt; return x / 2; }
int main() { auto a = half(8), b = half(3); printf("%d %d %d\n", a.has_value(), *a, b.value_or(-1)); return 0; }
