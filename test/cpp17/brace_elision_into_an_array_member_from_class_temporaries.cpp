#include <cstdio>
#include <array>
#include <cstddef>
// a braced list of class temporaries, with a trailing comma, as the one
// argument of a function template taking std::array (clang
// Builtins.h: Builtin::MakeInfos<NumBuiltins> ({ Builtin::Info{...}, ... }))
namespace Builtin {
struct Info { struct Off { unsigned Name = 0, Type = 0; } Offsets; int Header = 0; int Langs = 0; };
template <std::size_t N> constexpr auto MakeInfos(std::array<Info, N> Infos) -> std::array<Info, N> {
  for (auto &I : Infos) I.Header += 1;
  return Infos;
}
}
static constexpr auto Infos = Builtin::MakeInfos<3>({
  Builtin::Info{{1, 2}, 0, 7},
  Builtin::Info{{3, 4}, 0, 7},
  Builtin::Info{{5, 6}, 0, 7},
});
struct I { int x, y; };
struct A { I e[2]; int z; };
A a = {I{1, 2}, I{3, 4}, 5};
A b = {1, 2, 3, 4, 6};
int main() {
  std::array<I, 2> c = {I{7, 8}, I{9, 10}};
  std::printf("%u %d %d %d %d %d %d %d\n", Infos[2].Offsets.Name, Infos[1].Header, Infos[0].Langs,
              a.e[1].x, a.z, b.e[1].y, b.z, c[1].x);
}
