#include <cstdio>
// an alias template that fixes an outer parameter, passed as a template
// template argument: R<X> is Ser<Tag, X>, not Ser<X, ...> (llvm Orc
// WrapperFunction's `using ResultSerializer = detail::ResultSerializer<
// SPSRetTagT, RetT>` handed to WrapperFunctionHandlerHelper and, through a
// generic lambda called later, WrapperFunctionAsyncHandlerHelper)
template <typename Tag, typename T> struct Ser { static int id() { return 1; } };
template <typename Tag> struct Ser<Tag, char> { static int id() { return 10 + sizeof(Tag); } };
template <template <typename> class R, typename T> struct Helper {
  static int apply() { return R<T>::id(); }
};
template <typename F> int callLater(F f) { return f('x'); }
template <template <typename> class R> struct AsyncHelper {
  static int applyAsync() {
    return callLater([](auto v) { return R<decltype(v)>::id(); });
  }
};
template <typename Sig> struct Wrapper;
template <typename Tag, typename... Args> struct Wrapper<Tag(Args...)> {
private:
  template <typename T> using RS = Ser<Tag, T>;
public:
  static int run() { return Helper<RS, char>::apply() * 100 + Helper<RS, int>::apply(); }
  template <typename H> static int runAsync(H) {
    using A = AsyncHelper<RS>;
    return A::applyAsync();
  }
};
int main() {
  std::printf("%d %d %d %d\n", Wrapper<double(int)>::run(), Wrapper<short()>::run(),
              Wrapper<double(int)>::runAsync(0), Wrapper<int(char)>::runAsync(1));
}
