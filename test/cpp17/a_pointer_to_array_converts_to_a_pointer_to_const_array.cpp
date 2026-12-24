// AR<OT[2]> (&Tab[0], 4) with AR (const T *, size_t): OT (*)[2] converts to
// const OT (*)[2], a const array being an array of const elements. There was
// no viable constructor (llvm DWARFCFIProgram's getOperandTypes).
#include <cstdio>
#include <cstddef>
enum OT : unsigned char { A, B, C };
template <typename T> struct AR {
  const T *D; size_t N;
  AR(const T *d, size_t n) : D(d), N(n) {}
  const T &operator[](size_t i) const { return D[i]; }
};
static OT Tab[4][2];
AR<OT[2]> get() { Tab[3][1] = C; return AR<OT[2]>(&Tab[0], 4); }
int main() { AR<OT[2]> a = get(); std::printf("%d %d\n", (int)a.N, (int)a[3][1]); }
