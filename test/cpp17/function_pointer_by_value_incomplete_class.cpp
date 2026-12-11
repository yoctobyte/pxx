// A function type's by-value class parameter must be a complete type when
// the C is emitted: gcc's struct gcc_target holds hooks taking scalar_mode
// by value, declared before scalar_mode was defined in the C output, and
// the call through the hook passed an address instead of the value
// (pxx-built cc1 crashed in ix86_scalar_mode_supported_p). g++ prints "1 1".
#include <cstdio>
enum machine_mode { E_VOID, E_QI, E_SI, E_DI, E_TI };
struct smode;
struct target { bool (*scalar_mode_supported_p) (smode); };
extern target targetm;
struct sint;
template <typename T> struct traits { typedef machine_mode from_int; };
template <> struct traits<sint> { enum from_int { dummy = 0 }; };
template <typename T>
struct pod_mode
{
  typedef typename traits<T>::from_int from_int;
  machine_mode m_mode;
  constexpr operator machine_mode () const { return m_mode; }
  constexpr operator T () const { return from_int (m_mode); }
};
struct sint {
  typedef traits<sint>::from_int from_int;
  machine_mode m_mode;
  sint () {}
  constexpr sint (from_int m) : m_mode (machine_mode (m)) {}
  constexpr operator machine_mode () const { return m_mode; }
};
typedef pod_mode<sint> sint_pod;
struct smode {
  machine_mode m_mode;
  smode () {}
  constexpr smode (const sint &m) : m_mode (m) {}
  constexpr smode (const sint_pod &m) : m_mode (m) {}
  constexpr operator machine_mode () const { return m_mode; }
};
struct entry { unsigned bitsize; sint_pod m; };
entry tab[1] = { { 128, { E_TI } } };
const unsigned char mode_class[5] = { 10, 11, 12, 13, 14 };
__attribute__((noinline)) static bool supported (smode mode) { return mode_class[mode] == 14; }
target targetm = { supported };
int main ()
{
  int ok = targetm.scalar_mode_supported_p (tab[0].m);
  std::printf ("%d %d\n", ok, (int) supported (tab[0].m));
  return 0;
}
