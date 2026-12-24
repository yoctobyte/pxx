// function_ref<void (const int *)> F = Noop<K1>: a default argument naming a
// function template-id converts through the constructor template, as the
// same template-id written as the argument does. It stayed an overload set
// with no type (llvm Value.cpp:707, stripPointerCastsAndOffsets's
// `Func = NoopCallback<StripKind>`).
#include <cstdio>
#include <type_traits>
#include <utility>
template <typename Fn> class fref;
template <typename Ret, typename... Params> class fref<Ret(Params...)> {
  Ret (*callback)(void *callable, Params... params) = nullptr;
  void *callable;
  template <typename Callable> static Ret cb(void *c, Params... ps) { return (*reinterpret_cast<Callable *>(c))(std::forward<Params>(ps)...); }
public:
  template <typename Callable>
  fref(Callable &&c, std::enable_if_t<!std::is_same<std::remove_cv_t<std::remove_reference_t<Callable>>, fref>::value> * = nullptr)
      : callback(cb<std::remove_reference_t<Callable>>), callable(reinterpret_cast<void *>(&c)) {}
  Ret operator()(Params... ps) const { return callback(callable, std::forward<Params>(ps)...); }
};
enum K { K0, K1 };
int hits;
template <K k> static void Noop(const int *) { hits += 1 + k; }
static const int *strip1(const int *v, fref<void(const int *)> F = Noop<K1>) { F(v); return v; }
template <K k> static const int *strip(const int *v, fref<void(const int *)> F = Noop<k>) { F(v); return v; }
int main() {
  int x = 4;
  strip1(&x);
  strip<K1>(&x);
  strip<K0>(&x);
  strip<K0>(&x, [](const int *p) { hits += *p * 10; });
  std::printf("%d\n", hits);
}
