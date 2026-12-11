// A switch condition of class type converts through its conversion function
// to an integer or enum ([stmt.switch]/2). gcc switches on scalar_float_mode
// objects (default_libgcc_floating_mode_supported_p); pxx switched on the
// struct itself, so pxx-built cc1 built no _Float32/64/128 types and
// crashed in ix86_init_builtin_types. g++ prints "0 1 1".
#include <cstdio>
enum machine_mode { E_VOID, E_HF, E_SF, E_DF };
struct sfm {
  machine_mode m;
  constexpr sfm (machine_mode x) : m (x) {}
  constexpr operator machine_mode () const { return m; }
};
__attribute__((noinline)) bool sup (sfm mode)
{
  switch (mode)
    {
    case E_SF:
    case E_DF:
      return true;
    default:
      return false;
    }
}
int main ()
{
  std::printf ("%d %d %d\n", sup (sfm (E_HF)), sup (sfm (E_SF)), sup (sfm (E_DF)));
  return 0;
}
