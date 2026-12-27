// a data member and a later enum of the same name in one class: `r.Type`
// is the member, `enum Rec::Type` the enum (llvm ObjCopy IHexRecord)
#include <cstdio>
struct Rec {
  unsigned short Addr;
  unsigned short Type;
  enum Type { Data = 0, EndOfFile = 1, Ext = 4 };
  static int kind(int t) { return t == EndOfFile ? 10 : 20; }
};
int main() {
  Rec r; r.Addr = 3; r.Type = 4;
  r.Type += 1;
  Rec *p = &r;
  enum Rec::Type e = Rec::Ext;
  std::printf("%d %d %d %d %d\n", r.Type, p->Type, Rec::kind(Rec::EndOfFile), (int)e, (int)sizeof(Rec));
}
