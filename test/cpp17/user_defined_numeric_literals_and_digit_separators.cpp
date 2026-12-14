// numeric literals with a ud-suffix ([lex.ext]): a literal operator taking
// unsigned long long or long double, else the literal operator template
// with the literal's characters (std::chrono_literals: llvm's
// `ExponentialBackoff Backoff (MaxSeconds, 10ms, 500ms)`), digit
// separators, and std::string_literals' "ab"s
#include <chrono>
#include <cstdio>
#include <string>
using namespace std::chrono_literals;
using namespace std::string_literals;
struct M { long v; long count () const { return v; } };
constexpr long vl (long r) { return r; }
template <typename... T> constexpr long vl (long r, char c, T... t) { return c == '\'' ? vl (r, t...) : vl (r * 10 + (c - '0'), t...); }
template <char... C> constexpr M operator"" _q () { return M {vl (0, C...)}; }
constexpr M operator"" _q (long double d) { return M {(long) (d * 2)}; }
template <char... C> constexpr int operator"" _n () { return (int) sizeof... (C); }
constexpr unsigned long long operator"" _k (unsigned long long v) { return v * 1000; }
constexpr long double operator"" _h (long double v) { return v / 2; }
struct EB {
  using duration = std::chrono::steady_clock::duration;
  EB (duration T, duration mn = std::chrono::milliseconds (10), duration mx = std::chrono::milliseconds (500)) : a (mn), b (mx), t (T) {}
  duration a, b, t;
};
static long long ms (std::chrono::steady_clock::duration d) { return (long long) std::chrono::duration_cast<std::chrono::milliseconds> (d).count (); }
int main () {
  auto a = 1s + 2min + 3h;
  auto b = 1'500ms;
  auto c = 10us + 5ns;
  auto d = 1.5s;
  std::string s = "ab"s + "c";
  std::chrono::seconds MaxSeconds (90);
  EB e (MaxSeconds, 20ms, 400ms);
  printf ("%lld %lld %lld %.1f %s\n", (long long) a.count (), (long long) b.count (), (long long) c.count (), (double) d.count (), s.c_str ());
  printf ("%lld %lld %lld\n", ms (e.t), ms (e.a), ms (e.b));
  printf ("%ld %d %ld %d %llu %.2f\n", (123_q).count (), 4567_n, (2.5_q).count (), 1'000_n, 7_k, (double) 3.0_h);
  printf ("%u %lu %.1f %llx %d %g %d %d %.2f\n", 10u, 10ul, 1.5f, 0x1fULL, 0b101, 1e5, 0xabc, 1'000'000, 1'000.25);
  return 0;
}
