#include <cstdio>
// a built-in compound assignment whose left operand is a class with a
// conversion to an lvalue reference of an integer (llvm ARMJITSymbolFlags'
// `operator JITSymbolFlags::TargetFlagsType & ()`, `Flags |= Thumb`)
typedef unsigned char TF;
class Flags {
public:
  enum Names { None = 0, Thumb = 1 << 0, Other = 1 << 2 };
  operator TF &() { return F; }
private:
  TF F = 0;
};
int main() {
  Flags f;
  f |= Flags::Thumb;
  f |= Flags::Other;
  f += 8;
  TF v = f;
  ++f;
  std::printf("%d %d\n", (int)v, (int)(TF &)f);
}
