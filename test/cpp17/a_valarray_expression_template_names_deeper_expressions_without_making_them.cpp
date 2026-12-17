// std::valarray's expression templates: _Expr<_Clos, _Tp>::operator+ ()
// returns _Expr<_UnClos<__unary_plus, _Expr, _Clos>, _Tp>, one closure
// deeper, and so does each of its members. pxx made every instance a
// member's signature named, to the template depth limit (std::valarray<int>
// alone did not compile; nlohmann's unit tests include <valarray>). Deep
// expressions that are used are still made.
#include <cstdio>
#include <valarray>
int sq (int x) { return x * x; }
int main () {
  std::valarray<int> v {1, 2, 3, 4};
  std::valarray<int> w = v + v;
  std::valarray<int> x = v.apply (sq);
  std::valarray<int> y = ((v + v) * v - v + 1) * 2 - -v + ~v + (v * v * v * v * v);
  std::valarray<double> d {0.5, 1.5, 2.5};
  std::valarray<double> e = (d * 2.0 + d) / 2.0;
  std::valarray<int> s = v[std::slice (1, 2, 2)];
  std::valarray<bool> m = v > 2;
  std::printf ("%d %d %d %d %g %d %d %d %d %d\n", w[3], x[2], (int) w.size (), (v * 2 + 1).sum (), e[2], s[0], s[1],
               (int) m[3] + (int) m[0], y[0], y[3]);
  std::printf ("%d %d %d\n", y.max (), (v + v + v + v + v + v + v + v).sum (), (-(-(-v))).min ());
}
