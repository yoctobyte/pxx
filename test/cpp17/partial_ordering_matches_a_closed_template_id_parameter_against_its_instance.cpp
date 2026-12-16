#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>
template <class M> struct UL { M *m; };
struct Mx {};
struct CV {
  using steady_clock = std::chrono::steady_clock;
  using system_clock = std::chrono::system_clock;
  template <class D> int w(UL<Mx> &, const std::chrono::time_point<steady_clock, D> &) { return 1; }
  template <class D> int w(UL<Mx> &, const std::chrono::time_point<system_clock, D> &) { return 2; }
  template <class C, class D> int w(UL<Mx> &, const std::chrono::time_point<C, D> &) { return 3; }
};
struct None {};
template <class H, class T> struct TL { typedef H Head; typedef T Tail; };
struct NG { template <class T> static std::string GetName(int i) { return std::to_string(sizeof(T)) + ":" + std::to_string(i); } };
template <typename N> void Gen(None, std::vector<std::string> *, int) {}
template <typename N, typename Types> void Gen(Types, std::vector<std::string> *r, int i) {
  r->push_back(N::template GetName<typename Types::Head>(i));
  Gen<N>(typename Types::Tail(), r, i + 1);
}
int main() {
  UL<Mx> l; CV cv;
  std::printf("%d %d\n", cv.w(l, std::chrono::steady_clock::now()), cv.w(l, std::chrono::system_clock::now()));
  std::vector<std::string> r;
  Gen<NG>(TL<char, TL<int, TL<double, None>>>(), &r, 0);
  for (auto &s : r) std::printf("%s\n", s.c_str());
  std::mutex M; std::condition_variable C; bool N = true;
  std::unique_lock<std::mutex> L(M);
  bool ok = C.wait_until(L, std::chrono::steady_clock::now() + std::chrono::milliseconds(1), [&] { return N; });
  std::printf("%d\n", (int)ok);
}
