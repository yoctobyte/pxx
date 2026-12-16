#include <cstdio>
#include <tuple>
typedef void (*funcType)();
struct TestCase {
  funcType f; const char *name; int order;
  TestCase(funcType test, const char *file, unsigned line, const char *nm, int ord) : f(test), name(nm), order(ord + (int)line * 0 + (file ? 0 : 1)) {}
  TestCase &operator*(const char *n) { name = n; return *this; }
};
static TestCase *reg[8]; static int nreg;
static int regTest(const TestCase &tc) { reg[nreg++] = new TestCase(tc); return 0; }
template <typename T> static void func();
namespace {
template <typename Tuple> struct iter;
template <typename Type, typename... Rest> struct iter<std::tuple<Type, Rest...>> {
  iter(const char *file, unsigned line, int index) {
    regTest(TestCase(func<Type>, file, line, "x", int(line) * 1000 + index) * "case");
    iter<std::tuple<Rest...>>(file, line, index + 1);
  }
};
template <> struct iter<std::tuple<>> { iter(const char *, unsigned, int) {} };
}
template <typename T> static void func() { std::printf("func size %zu\n", sizeof(T)); }
static int dummy = (iter<std::tuple<char, int, double>>(__FILE__, 7, 0), 0);
int main() { for (int i = 0; i < nreg; ++i) { std::printf("%s %d ", reg[i]->name, reg[i]->order); reg[i]->f(); } }
