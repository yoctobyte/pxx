// `auto... x` in a generic lambda is a pack: sizeof..., folds, and a
// forwarding `auto &&F, auto &&... Args` that takes any number of
// arguments after F (std::apply of llvm::thread's GenericThreadProxy)
extern "C" int printf (const char *, ...);
template <typename F, typename... A> auto call (F f, A... a) { return f (a...); }
int g = 0;
void work (int a, int b) { g = a * 10 + b; }
int main () {
  auto l = [] (auto... x) { return (x + ... + 0); };
  auto m = [] (auto... x) { return (int) sizeof... (x); };
  auto p = [] (auto &&F, auto &&... Args) { F (Args...); };
  p (work, 4, 2);
  printf ("%d %d %d %d %d\n", l (1, 2, 3), m (), m (1, 'c', 2.0), call ([] (auto... x) { return (x * ...); }, 2, 3, 4), g);
  return 0;
}
