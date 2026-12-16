// A value template parameter's default naming an enumerator through a
// type parameter (`En L = En::Last`, En an enumeration) folds once En is
// known. pxx looked the name up only as a class member, so L had no value:
// a function template was not viable ("could not deduce L") and a class
// template's member saw L undeclared. llvm's EnumeratedArray<V, E,
// LargestEnum = E::Last, I = int, Size = 1 + I(LargestEnum)> stopped at
// "`Size` was not declared" (reported by frank, from LLVM unit tests).
#include <cstdio>
namespace ed {
enum class E { A, B, C, Last = C };
enum F { FA, FLast };
struct Q { static const int Last = 1; };
template <typename En, En L = En::Last> En f () { return L; }
template <typename En, int L = En::Last> int g () { return L; }
template <typename En, int L = (int) En::Last> int h () { return L; }
template <typename En, En L = En::FLast> En k () { return L; }
template <typename V, typename En, En Largest = En::Last, typename I = int, I Size = 1 + static_cast<I> (Largest)>
struct Arr {
  I size () const { return Size; }
  V u[Size];
};
int run () {
  Arr<int, E> a;
  Arr<char, E, E::B> b;
  std::printf ("%d %d %d %d\n", (int) f<E> (), g<Q> (), h<E> (), (int) k<F> ());
  std::printf ("%d %d %d\n", a.size (), (int) sizeof a, b.size ());
  return 0;
}
}
int main () { return ed::run (); }
