// A function template names itself with template arguments inside its own
// body (f<T> (n - 1)), and so does a second overload of an earlier template
// (gcc machmode.h: dyn_cast <T> (m.else_void ()) inside dyn_cast (const
// opt_mode<U> &)). Both were parsed as < and > comparisons.
#include <stdio.h>
template <typename T, typename U> inline T dyn_cast (U *p) { return (T) p; }
enum machine_mode { A, B };
template <typename T> struct opt_mode { int m; machine_mode else_void () const { return (machine_mode) m; } };
template <typename T> inline opt_mode<T> dyn_cast (machine_mode m) { return opt_mode<T>{(int) m + 1}; }
template <typename T, typename U> inline opt_mode<T> dyn_cast (const opt_mode<U> &m) { return dyn_cast <T> (m.else_void ()); }
struct sm {};
template <class T> T f(int n) { return n ? f<T>(n - 1) + 1 : T(); }
int main() { opt_mode<int> o{1}; printf("%d %d\n", dyn_cast<sm>(o).m, f<int>(4)); }
