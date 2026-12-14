// a parameter of a class template's specialization nothing else had
// instantiated still converts (its converting constructor template is
// seen), and the skipped operand of || in a constructor's enable_if is
// still substituted: a decltype that fails there removes the candidate
// (llvm's JSON.cpp: PrintValue (R, ErrorPath, PrintValue) with an
// ArrayRef<Segment> parameter, and OStream::rawValue ("[]") against
// function_ref<void (raw_ostream &)> and StringRef)
extern "C" int printf (const char *, ...);
#include <type_traits>
#include <utility>
#include <vector>
template <typename T> struct AR {
  const T *p; unsigned n;
  template <typename A> AR (const std::vector<T, A> &v) : p (v.data ()), n ((unsigned) v.size ()) {}
};
template <typename R> int h (AR<int> p, R &r) { return (int) p.n; }
struct C { int operator() (int) const { return 1; } };

template <typename Fn> class FR;
template <typename Ret, typename... Params> class FR<Ret (Params...)> {
  void *c;
public:
  template <typename Callable>
  FR (Callable &&callable,
      std::enable_if_t<!std::is_same<std::remove_cv_t<std::remove_reference_t<Callable>>, FR>::value> * = nullptr,
      std::enable_if_t<std::is_void<Ret>::value ||
                       std::is_convertible<decltype (std::declval<Callable> () (std::declval<Params> ()...)), Ret>::value> * = nullptr)
    : c (nullptr) {}
};
struct OS {};
struct SR { const char *p; SR (const char *q) : p (q) {} };
struct J {
  int raw (FR<void (OS &)> f) { return 1; }
  int raw (SR s) { return 2; }
};
int main () {
  std::vector<int> ep {1, 2, 3};
  C c; int x = 0;
  bool b = true;
  J j;
  auto rec = [&] (AR<int> path, auto &self) -> int { return (int) path.n; };
  printf ("%d %d %d\n", h (ep, c), h (ep, x), rec (ep, rec));
  printf ("%d %d %d\n", j.raw ("x"), j.raw (b ? "[]" : "[ ... ]"), j.raw ([] (OS &) {}));
  return 0;
}
