#include <stdio.h>
struct S { int v; S(int x) : v(x) { printf("S%d\n", v); } S(const S &o) : v(o.v) { printf("copyS%d\n", v); } ~S() { printf("~S%d\n", v); } };
template <class T, class C> static void isort(T *a, int n, C less) {
  for (int i = 1; i < n; i++) { T v = a[i]; int j = i; while (j > 0 && less(v, a[j - 1])) { a[j] = a[j - 1]; j--; } a[j] = v; }
}
static auto adder(int k) { return [k](int x) { return x + k; }; }
static auto make() { S s(7); return [s] { return s.v * 2; }; }
int main() {
  auto add5 = adder(5);
  printf("adder %d\n", add5(10));
  int t = 0;
  auto outer = [&] { auto inner = [&] { t += 3; }; inner(); inner(); };
  outer();
  printf("t %d\n", t);
  S s(4);
  auto rs = [&s] { s.v++; return s.v; };
  { int r = rs(); printf("rs %d %d\n", r, s.v); }
  int total = 0;
  for (int i = 0; i < 4; i++) { auto f = [i, &total] { total += i * i; }; f(); }
  printf("total %d\n", total);
  int arr[6] = {5, 2, 9, 1, 7, 3};
  isort(arr, 6, [](int a, int b) { return a > b; });
  for (int i = 0; i < 6; i++) printf("%d ", arr[i]);
  printf("\n");
  {
    auto m = make();
    printf("make %d\n", m());
  }
  printf("end\n");
  return 0;
}
