// a pointer to member whose member type is a class template specialization,
// as a class template's parameter type: cmake's cmArgumentParser<Result>::
// BindParsedKeywords (std::vector<cm::string_view> Result::*), and the
// member reached through it is that class (`(r.*m).emplace_back (arg)`)
extern "C" int printf (const char *, ...);
struct V { int n = 0; };
template <typename T> struct TV {
  T n {};
  void add (T k) { n += k; }
};
template <typename R> struct P {
  V R::*mv = nullptr;
  TV<int> R::*mi = nullptr;
  TV<double> R::*md = nullptr;
  P &a (V R::*m) { mv = m; return *this; }
  P &b (TV<int> R::*m) { mi = m; return *this; }
  P &c (TV<double> R::*m) { md = m; return *this; }
  void run (R &r) const { (r.*mi).add (5); (r.*md).add (0.5); (r.*mv).n = 2; }
  void runp (R *r) const { (r->*mi).add (1); }
};
struct GA { V x; TV<int> y; TV<double> z; };
int main () {
  P<GA> p;
  p.a (&GA::x).b (&GA::y).c (&GA::z);
  GA g;
  p.run (g);
  p.runp (&g);
  printf ("%d %d %d\n", g.x.n, g.y.n, (int) (g.z.n * 10));
  return 0;
}
