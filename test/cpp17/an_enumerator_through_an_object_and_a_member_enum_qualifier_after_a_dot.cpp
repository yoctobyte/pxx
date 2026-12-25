// An enumerator named through an object, `t.K`, with K never named
// otherwise, read an unset 0 (its values were computed only for a name);
// and `TLI.ReciprocalEstimate::Disabled` (llvm DAGCombiner), a member enum
// as the qualifier after a dot, was "not a namespace or class".
#include <cstdio>
struct TLB {
  enum ReciprocalEstimate : int { Unspecified = -1, Disabled = 0, Enabled = 1 };
  enum { K = 9 };
  int v = 3;
  int self(const TLB &o) const { return o.ReciprocalEstimate::Enabled * 100 + o.K; }
};
struct TL : TLB { int w = 4; };
int f(const TL &TLI, const TL *P) {
  int a = TLI.ReciprocalEstimate::Unspecified;
  int b = TLI.TLB::v;
  int c = P->ReciprocalEstimate::Enabled;
  int d = TLI.K;
  return a * 1000 + b * 100 + c * 10 + d;
}
struct B { enum RE : int { U = -1, D = 0, E = 1 }; enum { K = 9 }; };
struct T : B { };
int a1(T &t) { return t.K; }
int a3(T &t) { return t.D + t.E; }
int a4(T *p) { return p->E; }
int main() { TL t; T u; std::printf("%d %d %d %d %d\n", f(t, &t), t.self(t), a1(u), a3(u), a4(&u)); }
