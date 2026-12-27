#include <cstdio>
// a default template argument through explicit specializations keyed by
// enumerators of an unscoped enum with a fixed underlying type (clang
// ByteCode PrimType.h: template <PrimType Name, class T = typename
// PrimConv<Name>::T> bool BitCastPrim; PrimConv<PT_Uint8> took
// PrimConv<PT_FixedPoint>'s T)
enum PrimType : unsigned { PT_Sint8 = 0, PT_Uint8 = 1, PT_Bool = 10, PT_FixedPoint = 11, PT_Ptr = 13 };
template <PrimType T> struct PrimConv;
template <> struct PrimConv<PT_Sint8> { using T = signed char; };
template <> struct PrimConv<PT_Uint8> { using T = unsigned char; };
template <> struct PrimConv<PT_Bool> { using T = bool; };
template <> struct PrimConv<PT_Ptr> { using T = void *; };
template <> struct PrimConv<PT_FixedPoint> { using T = long double; };
template <PrimType Name, class T = typename PrimConv<Name>::T> int size() { return (int)sizeof(T); }
template <PrimType Name, class T = typename PrimConv<Name>::T> int sizeOf(int k) { return (int)sizeof(T) * k; }
int main() {
  std::printf("%d %d %d %d %d\n", size<PT_Uint8>(), size<PT_FixedPoint>(), sizeOf<PT_Bool>(1), size<PT_Ptr>(),
              size<PT_Sint8>());
}
