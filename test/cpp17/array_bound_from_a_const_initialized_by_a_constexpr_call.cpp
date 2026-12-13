// An array bound naming a namespace-scope const whose initializer is a
// constexpr call taking an array by reference (`static const unsigned
// NumSignals = std::size (Signals); static struct sigaction
// PrevActions[NumSignals];`, llvm CrashRecoveryContext.cpp) folds, also
// when a function analysed first uses the array. Three gaps: the
// evaluator could not bind a reference parameter to an array that is not
// constexpr (std::size reads none of it), sema analysed the const's
// initializer only later (evaluated raw, the call took the wrong
// overload), and a const array of unknown bound was not completed from its
// initializer on use. The array came out `static int Prev[];`, its uses
// in the early function an undeclared name.
#include <stdio.h>
#include <iterator>
static void install ();
int use () { install (); return 0; }
static const int Sig[] = {3, 4, 5};
static const unsigned NumSig = std::size (Sig);
static int Prev[NumSig];
static const unsigned NumSig2 = sizeof (Sig) / sizeof (Sig[0]);
static long Prev2[NumSig2 + 1];
template <class T, unsigned long N> constexpr unsigned long sz (const T (&)[N]) { return N; }
constexpr unsigned long byref (const int (&a)[3]) { return 3; }
static const unsigned N3 = byref (Sig);
static int B3[N3];
static const unsigned N4 = sz (Sig);
static int B4[N4 * 2];
static void install () {
  for (unsigned i = 0; i != NumSig; ++i) Prev[i] = Sig[i] * 2;
  for (unsigned i = 0; i != NumSig2 + 1; ++i) Prev2[i] = (long) i * 3;
  B3[2] = 7;
  B4[5] = 8;
}
int main () {
  use ();
  printf ("%d %d %d\n", Prev[0], Prev[2], (int) sizeof (Prev));
  printf ("%ld %d %d %d %d %d\n", Prev2[3], (int) sizeof (Prev2), B3[2], (int) sizeof (B3), B4[5], (int) sizeof (B4));
}
