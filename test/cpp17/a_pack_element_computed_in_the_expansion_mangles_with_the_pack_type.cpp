// Every element of a non-type pack has the pack parameter's type. An
// element computed in the expansion itself (gtest's MakeIndexSequence:
// IndexSequence<I..., (sizeofT + I)..., 2 * sizeofT>) had no type, and
// pxx mangled it L?24E: the generated C named a struct with a `?` in it
// (llvm DLangDemangleTest).
#include <cstddef>
#include <cstdio>
#include <typeinfo>
template <size_t... Is> struct IndexSequence { using type = IndexSequence; };
template <bool plus_one, typename T, size_t sizeofT> struct DoubleSequence;
template <size_t... I, size_t sizeofT> struct DoubleSequence<true, IndexSequence<I...>, sizeofT> {
  using type = IndexSequence<I..., (sizeofT + I)..., 2 * sizeofT>;
};
template <size_t... I, size_t sizeofT> struct DoubleSequence<false, IndexSequence<I...>, sizeofT> {
  using type = IndexSequence<I..., (sizeofT + I)...>;
};
template <size_t N>
struct MakeIndexSequenceImpl
    : DoubleSequence<N % 2 == 1, typename MakeIndexSequenceImpl<N / 2>::type, N / 2>::type {};
template <> struct MakeIndexSequenceImpl<0> : IndexSequence<> {};
template <size_t... Is> int count(IndexSequence<Is...>) { return (int)sizeof...(Is); }
int main() {
  using S = MakeIndexSequenceImpl<5>::type;
  std::printf("%d %s\n", count(S()), typeid(S).name());
}
