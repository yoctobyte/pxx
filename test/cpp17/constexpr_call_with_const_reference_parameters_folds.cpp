#include <algorithm>
#include <cstdio>
constexpr int byref(const int &a, const int &b) { return a < b ? b : a; }
template <class T> constexpr const T &tmax(const T &a, const T &b) { return a < b ? b : a; }
enum E { e1 = 3, e2 = 8 };
constexpr int byenum(const E &e) { return e * 2; }
struct S1 { char a[byref(2, 5)]; };
struct S2 { char a[tmax(2, 6)]; };
struct S3 { char a[std::max(2, 12)]; };
struct S4 { char a[std::min<long>(30, 13)]; };
struct S5 { char a[byenum(e2)]; };
template <int N> struct T { static constexpr int v = N; };
int main() { std::printf("%zu %zu %zu %zu %zu %d\n", sizeof(S1), sizeof(S2), sizeof(S3), sizeof(S4), sizeof(S5), T<std::max(4, 7)>::v); }
