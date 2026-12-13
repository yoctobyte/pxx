// an enumerator named through an object (`this->ONE_PACKAGE`, `r.EQ`,
// `p->MANY`) is its value: the emitted C read it as a struct field, "no
// member named 'EQ' in this struct/union" (cmake cmCPackIFWGenerator.cxx,
// cmPkgConfigResolver.cxx, CTest/cmCTestGIT.cxx)
#include <cstdio>
struct Req { enum Op { ANY, EQ, LT }; Op Operation = ANY; };
struct Gen {
  enum Method { ONE_PACKAGE, MANY };
  Method m = MANY;
  enum FieldT { FieldNone, FieldA };
  FieldT Field = FieldNone;
  bool one() const { return this->m == this->ONE_PACKAGE; }
};
int main() {
  Req r; r.Operation = r.EQ;
  Gen g; Gen *p = &g;
  std::printf("%d %d %d %d\n", (int)r.Operation, g.one(), (int)g.Field, (int)p->MANY);
  return 0;
}
