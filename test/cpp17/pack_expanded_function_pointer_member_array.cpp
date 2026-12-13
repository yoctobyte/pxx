// A member array of function pointers initialized from a pack expansion,
// `fs {&ip<T>...}` (fmt's format_string_checker parse_funcs_). pxx emits
// a compound literal of type `int (*[N]) (int)`, which its C frontend
// read as a single pointer ("expected '}'").
extern "C" int printf (const char *, ...);
template <typename T> int ip (int x) { return x + (int) sizeof (T); }
using pf = int (*) (int);
template <typename... T> struct chk {
  pf fs[sizeof... (T) > 0 ? sizeof... (T) : 1];
  int ts[sizeof... (T) > 0 ? sizeof... (T) : 1];
  constexpr chk () : fs {&ip<T>...}, ts {(int) sizeof (T)...} {}
};
int main () {
  chk<int &, char> a; chk<double> b; chk<char, char, char> c;
  printf ("%d %d %d %d %d\n", a.fs[0] (1), a.fs[1] (1), b.fs[0] (0), c.fs[2] (5), a.ts[0] + c.ts[1]);
}
