// A class-typed array index converts through its conversion function to
// an integer or enum ([over.built]/14). gcc indexes mode_class[] with a
// scalar_int_mode (operator machine_mode); pxx subscripted with the
// object's address instead, and pxx-built cc1 crashed in
// init_derived_machine_modes. g++ prints "13 13 12".
#include <cstdio>
enum machine_mode { E_VOID, E_QI, E_SI, E_DI };
struct sim {
  enum from_int { dummy = 0 };
  machine_mode m;
  constexpr sim (from_int m) : m ((machine_mode) m) {}
  constexpr operator machine_mode () const { return m; }
};
const unsigned char mode_class[4] = { 10, 11, 12, 13 };
int pm = 1;
#define DImode (sim ((sim::from_int) E_DI))
#define SImode (sim ((sim::from_int) E_SI))
#define Pmode (pm ? DImode : SImode)
#define GET_MODE_CLASS(M) ((int) mode_class[M])
int main ()
{
  sim s = DImode;
  std::printf ("%d %d %d\n", GET_MODE_CLASS (s), GET_MODE_CLASS (Pmode), GET_MODE_CLASS (SImode));
  return 0;
}
