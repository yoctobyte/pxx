// equal to g++: copy-initialization from another class type uses its
// non-explicit conversion function when no constructor takes the source
// (gcc machmode.h: `mode = apply_result_mode[regno]` assigns a
// pod_mode<fixed_size_mode> through its operator T())
#include <stdio.h>
enum machine_mode { VOIDmode, QImode, HImode };
template <class T> struct mode_traits { enum from_int { dummy = 0 }; };
template <class T> struct pod_mode {
  typedef typename mode_traits <T>::from_int from_int;
  machine_mode m_mode;
  constexpr operator machine_mode () const { return m_mode; }
  constexpr operator T () const { return from_int (m_mode); }
  pod_mode &operator = (const T &m) { m_mode = m; return *this; }
};
class scalar_mode {
public:
  typedef mode_traits <scalar_mode>::from_int from_int;
  scalar_mode () {}
  constexpr scalar_mode (from_int m) : m_mode (machine_mode (m)) {}
  constexpr operator machine_mode () const { return m_mode; }
  machine_mode m_mode;
};
typedef pod_mode <scalar_mode> scalar_mode_pod;
class fixed_size_mode {
public:
  typedef mode_traits <fixed_size_mode>::from_int from_int;
  fixed_size_mode () {}
  constexpr fixed_size_mode (from_int m) : m_mode (machine_mode (m)) {}
  constexpr fixed_size_mode (const scalar_mode &m) : m_mode (m) {}
  constexpr fixed_size_mode (const scalar_mode_pod &m) : m_mode (m) {}
  constexpr operator machine_mode () const { return m_mode; }
  machine_mode m_mode;
};
typedef pod_mode <fixed_size_mode> fixed_size_mode_pod;
fixed_size_mode_pod table[3];
struct cst { scalar_mode_pod mode; };
int main () {
  table[1].m_mode = HImode; fixed_size_mode mode; int n = 0;
  for (int r = 0; r < 3; r++) if ((mode = table[r]) != VOIDmode) n += mode;
  cst c; c.mode.m_mode = QImode; scalar_mode sm; sm = c.mode;
  printf ("%d %d\n", n, (int) sm);
  return 0;
}
