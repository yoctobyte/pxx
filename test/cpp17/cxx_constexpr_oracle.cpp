// The g++ oracle for cxx_constexpr.pas: each line is a constant expression
// (forced constant by a constexpr variable) and its value.
#include <cstdio>
constexpr int fact(int n) { return n <= 1 ? 1 : n * fact(n - 1); }
constexpr int sumto(int n) { int s = 0; for (int i = 1; i <= n; ++i) s += i; return s; }
constexpr unsigned fib(unsigned n) { unsigned a = 0, b = 1; while (n--) { unsigned t = a + b; a = b; b = t; } return a; }
enum E { EA = 5, EB, EC = EA * 3 };
enum class ES : short { esa };
enum EL { ELBIG = 1L << 40 };
template <int N> struct K { static constexpr int v = N * 2 + 1; };
template <int N> struct Wn { enum { width = N * 2, next }; };
template <class T> struct Bv { enum { value = 3 }; };
template <class T> struct Ws { enum { width = sizeof(T) * 8, sgn = (T)(-1) < 0 }; };
template <class T> struct Dv : Bv<T> { using Bv<T>::value; enum { width = value + 1 }; };
#define SHOW(name, expr) do { constexpr long long x_ = (expr); printf("%s %lld\n", name, x_); } while (0)
int main() {
  SHOW("div", -7 / 2);
  SHOW("mod", -7 % 2);
  SHOW("uwrap", 1u - 2);
  SHOW("uchar", (unsigned char)300);
  SHOW("sar", -1 >> 1);
  SHOW("sizeof_ld", sizeof(long double));
  SHOW("alignof_d", alignof(double));
  SHOW("logic", (5 > 3) && (2 < 1));
  SHOW("xor", 7 ^ 3);
  SHOW("cond", 3 > 2 ? 10 : 20);
  SHOW("enum", EC + EB);
  SHOW("sizeof_es", sizeof(ES));
  SHOW("sizeof_el", sizeof(EL));
  SHOW("cmpu", -1 < 0u);
  SHOW("fact", fact(10));
  SHOW("sumto", sumto(100));
  SHOW("fib", fib(40));
  SHOW("tparam", K<7>::v);
  SHOW("tenum", Wn<5>::width + 100 * Wn<5>::next);
  SHOW("tusing", Dv<int>::width);
  SHOW("tsizeof", Ws<long>::width + 1000 * Ws<unsigned>::sgn + 10000 * Ws<short>::sgn);
}
