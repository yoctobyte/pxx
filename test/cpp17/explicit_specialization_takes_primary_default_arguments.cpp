// an explicit specialization of a function template has the primary
// template's default arguments ([temp.expl.spec]): cmake's
// getTypedProperty<PropertyType> (tgt, p), whose third parameter's default
// is only on the primary's declaration
extern "C" int printf (const char *, ...);
template <typename P> P get (int a, int *g = nullptr);
template <> bool get<bool> (int a, int *g) { return g ? *g : a > 0; }
template <> int get<int> (int a, int *g) { return g ? *g : a; }
template <typename P> P check (int a) { P v = get<P> (a); return v; }
int main () {
  int k = 9;
  printf ("%d %d %d %d\n", (int) get<bool> (2), get<int> (3), get<int> (3, &k), check<int> (4) + check<bool> (1));
  return 0;
}
