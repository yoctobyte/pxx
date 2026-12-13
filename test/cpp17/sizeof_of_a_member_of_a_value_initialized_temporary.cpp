// sizeof (T ().m): `T ()` reads as a function type-id, but the `.` after it
// makes the operand an expression ([dcl.ambig.res]); the parser took the
// type-id and expected `)` (cmake cmELF.cxx's static_assert (sizeof
// (ELF_Dyn ().d_un.d_val) == sizeof (ELF_Dyn ().d_un.d_ptr)))
#include <cstdio>
struct Dyn { union { long d_val; long d_ptr; } d_un; };
struct T1 { using ELF_Dyn = Dyn; };
template <class Types> struct Impl {
  using ELF_Dyn = typename Types::ELF_Dyn;
  static_assert(sizeof(ELF_Dyn().d_un.d_val) == sizeof(ELF_Dyn().d_un.d_ptr), "same size");
  int n() const { return (int)sizeof(ELF_Dyn().d_un.d_val); }
};
struct Plain {
  using D = Dyn;
  static_assert(sizeof(D().d_un.d_val) == 8, "8");
};
int main() { Impl<T1> i; std::printf("%d %d\n", i.n(), (int)sizeof(Dyn().d_un)); return 0; }
