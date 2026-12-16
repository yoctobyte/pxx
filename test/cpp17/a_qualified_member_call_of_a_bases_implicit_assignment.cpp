// `this->MAR<T>::operator= (o)` and `o.MAR<T>::operator= (MAR<T> ())`
// with MAR declaring no operator= of its own: its implicit assignment on
// the MAR subobject, which hides the base AR's (a deleted template here,
// as in llvm's ArrayRef). pxx had the unqualified forms only; qualified
// through a member access it was "no member operator=", or found AR's
// deleted template alone and was "no viable function" (llvm
// OwningArrayRef's move assignment, ArrayRef.h:472).
#include <cstdio>
#include <utility>
#include <type_traits>
template <class T> struct AR { const T *d = nullptr; unsigned n = 0;
  template <class U> std::enable_if_t<std::is_same<U, T>::value, AR<T>> &operator= (U &&) = delete; AR () = default; AR (const T *p, unsigned k) : d (p), n (k) {} };
template <class T> struct MAR : AR<T> { MAR () = default; MAR (T *p, unsigned k) : AR<T> (p, k) {} T *data () const { return const_cast<T *> (this->d); } };
template <class T> struct OAR : MAR<T> {
  OAR () = default;
  OAR (unsigned k) : MAR<T> (new T[k], k) {}
  OAR (OAR &&o) { *this = std::move (o); }
  OAR &operator= (OAR &&o) { delete[] this->data (); this->MAR<T>::operator= (o); o.MAR<T>::operator= (MAR<T> ()); return *this; }
  ~OAR () { delete[] this->data (); }
};
struct P { int v = 1; };
struct Q : P { Q () = default; Q (int k) { v = k; } Q &set (const Q &o) { this->P::operator= (o); return *this; } };
int main () { OAR<int> a (3); OAR<int> b (std::move (a)); Q q (7), r; r.set (q); Q s; s.P::operator= (q); std::printf ("%u %u %d %d\n", b.n, a.n, r.v, s.v); }
