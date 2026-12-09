#include <stdio.h>
#include <stdlib.h>
struct V { int a, b; };
typedef int (*binop)(int, int);
static int apply(binop f, int x, int y) { return f(x, y); }
static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
int main() {
  int (*sq)(int) = [](int x) { return x * x; };
  printf("%d\n", sq(7));
  printf("%d %d\n", apply([](int a, int b) { return a + b; }, 3, 4), apply([](int a, int b) { return a * b; }, 3, 4));
  auto p = +[](double d) { return d / 2; };
  printf("%.2f\n", p(5.0));
  void (*hello)() = [] { printf("hello\n"); };
  hello();
  V (*mk)(int) = [](int k) { V v{k, k + 1}; return v; };
  V v = mk(10);
  printf("%d %d\n", v.a, v.b);
  int (*sumv)(V) = [](V w) { return w.a + w.b; };
  printf("%d\n", sumv(v));
  int arr[5] = {5, 1, 4, 2, 3};
  qsort(arr, 5, sizeof(int), [](const void *a, const void *b) { return *(const int *)b - *(const int *)a; });
  qsort(arr, 2, sizeof(int), cmp);
  for (int i = 0; i < 5; i++) printf("%d ", arr[i]);
  printf("\n");
  return 0;
}
