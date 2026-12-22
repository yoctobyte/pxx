// smoke.cc: what build.sh's new g++ 15 compiles and runs
#include <algorithm>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
struct shape { virtual ~shape () = default; virtual double area () const = 0; };
struct sq : shape { double s; explicit sq (double x) : s (x) {} double area () const override { return s * s; } };
struct ci : shape { double r; explicit ci (double x) : r (x) {} double area () const override { return 3 * r * r; } };
template <typename... T> auto sum (T... t) { return (t + ...); }
int main () {
  std::vector<std::unique_ptr<shape>> v;
  v.push_back (std::make_unique<sq> (2)); v.push_back (std::make_unique<ci> (3));
  std::map<std::string, double> m;
  for (auto &p : v) m[dynamic_cast<sq *> (p.get ()) ? "square" : "circle"] = p->area ();
  for (auto &[k, a] : m) std::cout << k << ' ' << a << '\n';
  std::vector<int> n {5, 3, 9, 1};
  std::sort (n.begin (), n.end (), [] (int a, int b) { return a > b; });
  for (int x : n) std::cout << x << ' ';
  try { n.at (9); } catch (const std::out_of_range &) { std::cout << "caught "; }
  std::cout << sum (1, 2, 3.5) << '\n';
}
