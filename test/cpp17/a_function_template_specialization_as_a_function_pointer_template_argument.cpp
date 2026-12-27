#include <cstdio>
#include <initializer_list>
// a member function template declared after its use in another member
// template's body, called with an empty pack expansion (clang
// ASTMatchersInternal.h: VariadicFunction::operator() (Arg1, Args...)
// calls the private Execute (Arg1, static_cast<const ArgT &> (Args)...)
// that follows it), Func a function template's specialization, written
// dependent in a derived class's base (VariadicDynCastAllOfMatcher's
// makeDynCastAllOfComposite<T, U>) and plainly: Func was emitted unbound,
// and every spelling of the plain one made an instance of its own
template <typename T> struct Ref { const T *const *p; unsigned n; };
template <typename ResultT, typename ArgT, ResultT (*Func)(Ref<ArgT>)>
struct VariadicFunction {
  ResultT operator()() const { return Func({nullptr, 0}); }
  template <typename... ArgsT>
  ResultT operator()(const ArgT &Arg1, const ArgsT &... Args) const {
    return Execute(Arg1, static_cast<const ArgT &>(Args)...);
  }
private:
  template <typename... ArgsT> ResultT Execute(const ArgsT &... Args) const {
    const ArgT *const ArgsArray[] = {&Args...};
    return Func(Ref<ArgT>{ArgsArray, sizeof...(ArgsT)});
  }
};
template <typename T, typename U> int sumT(Ref<U> r) { int s = 0; for (unsigned i = 0; i < r.n; i++) s += *r.p[i]; return s * 10 + (int)r.n + (int)sizeof(T); }
template <typename T, typename U>
struct Dyn : VariadicFunction<int, U, sumT<T, U>> { constexpr Dyn() {} };
const Dyn<char, int> allOf;
int f(const Dyn<char, int> &m) { return m(4); }
const VariadicFunction<int, int, sumT<short, int>> anyOf = {};
int g(const VariadicFunction<int, int, sumT<short, int>> &m) { return m(5, 6); }
int main() { std::printf("%d %d %d %d\n", allOf(), f(allOf), allOf(1, 2, 3), g(anyOf)); }
