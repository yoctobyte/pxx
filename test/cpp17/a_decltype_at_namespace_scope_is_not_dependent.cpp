#include <cstdio>
#include <string>
#include <tuple>
void appendCtor(int, int) {}
void transformCtor(int) {}
using AppendFn = decltype(&appendCtor);
using TransformFn = decltype(&transformCtor);
using P = std::tuple<const char *, AppendFn, TransformFn>;
template <class T> struct Info { T param; int index; };
template <class T> struct WithParam { typedef T ParamType; };
struct Suite : WithParam<P> {};
template <class T> std::string Name(const Info<T> &i) { return std::to_string(i.index); }
int main() {
  Info<Suite::ParamType> info{P{"x", &appendCtor, &transformCtor}, 3};
  std::string s = ((Name<Suite::ParamType>))(info);
  std::printf("%s\n", s.c_str());
}
