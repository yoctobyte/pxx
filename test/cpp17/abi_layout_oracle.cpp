// The g++ oracle for abi_layout.pas: prints the same lines the harness does.
// Built with -fno-rtti -rdynamic; vtable entries are named through dladdr.
#include <cstdio>
#include <string>
#include <cstddef>
#include <dlfcn.h>

struct E {};
struct E2 {};
struct P { char c; int i; };
struct Q : P { char d; };
struct T1 { int i; char c; T1(); };
struct T2 : T1 { char d; };
struct F : E { E e; };
struct G : E, E2 { int x; };
struct H : E { int i; E e2; };
struct BF { int a : 3; int b : 30; char c : 2; long long : 0; char d; };
struct B1 { virtual void h(); virtual ~B1(); int b1; };
struct B2 { virtual void h2(); int b2; };
struct D : B1, B2, E { void h2() override; virtual void nd(); char z; };
struct PV { virtual void p() = 0; virtual void q(); };
struct PVD : PV { void q() override; };
struct M { virtual void m(int) const; };
struct N2 : B2, M { void m(int) const override; void h2() override; long n; };
struct X1 : D { void h() override; void h2() override; int x1; };
struct B3 : B2 { virtual void k(); char b3; };
struct Z : B1, B3 { void k() override; void h2() override; };
void X1::h() {} void X1::h2() {} void B3::k() {} void Z::k() {} void Z::h2() {}
// virtual bases
struct VV { virtual void f(); int v; };
struct VA : virtual VV { int a; };
struct VB2 : virtual VV { char b; };
struct VD : VA, VB2 { int d; };
struct VE0 {};
struct VW : virtual VE0 { int w; };
struct VNE { virtual void g(); };
struct VP2 : virtual VNE { int p; };
struct VV2 { int v2; };
struct VQ : VA, virtual VV2 { long q; };
void VV::f() {} void VNE::g() {}
T1::T1() {}
void B1::h() {} B1::~B1() {} void B2::h2() {} void D::h2() {} void D::nd() {}
void PV::q() {} void PVD::q() {} void M::m(int) const {} void N2::m(int) const {} void N2::h2() {}

extern void *vt_D[] __asm__("_ZTV1D");
extern void *vt_PVD[] __asm__("_ZTV3PVD");
extern void *vt_N2[] __asm__("_ZTV2N2");
extern void *vt_X1[] __asm__("_ZTV2X1");
extern void *vt_Z[] __asm__("_ZTV1Z");

static void L(const char *n, size_t s, size_t a) { printf("L %s size=%zu align=%zu\n", n, s, a); }
static void O(const char *n, const char *what, long off) { printf("O %s %s %ld\n", n, what, off); }
static void V(const char *n, void **vt, int cnt) {
  for (int i = 0; i < cnt; i++) {
    Dl_info di;
    if (vt[i] && dladdr(vt[i], &di) && di.dli_sname && di.dli_saddr == vt[i]) {
      // without virtual bases D2 (base object) and D1 (complete object) are
      // one function under two names; dladdr may return either, the vtable
      // slot is D1 by the ABI
      std::string nm = di.dli_sname;
      size_t k = nm.rfind("D2Ev");
      if (k != std::string::npos && k + 4 == nm.size()) nm.replace(k, 4, "D1Ev");
      printf("V %s %d %s\n", n, i, nm.c_str());
    }
    else
      printf("V %s %d %ld\n", n, i, (long)vt[i]);
  }
}
#define VBOFF(o, k) (((long *)*(void **)&(o))[k])
#define OBJOFF(B_, o) ((long)((char *)static_cast<B_ *>(&o) - (char *)&o))
#define BASEOFF(D_, B_) ((long)(char *)static_cast<B_ *>((D_ *)0x1000) - 0x1000)

int main() {
  L("Q", sizeof(Q), alignof(Q)); O("Q", "d", offsetof(Q, d));
  L("T2", sizeof(T2), alignof(T2)); O("T2", "d", offsetof(T2, d));
  L("F", sizeof(F), alignof(F)); O("F", "e", offsetof(F, e));
  L("G", sizeof(G), alignof(G)); O("G", "E2", BASEOFF(G, E2)); O("G", "x", offsetof(G, x));
  L("H", sizeof(H), alignof(H)); O("H", "e2", offsetof(H, e2));
  L("BF", sizeof(BF), alignof(BF)); O("BF", "d", offsetof(BF, d));
  L("D", sizeof(D), alignof(D)); O("D", "B2", BASEOFF(D, B2)); O("D", "E", BASEOFF(D, E));
  O("D", "z", offsetof(D, z));
  L("PVD", sizeof(PVD), alignof(PVD));
  L("N2", sizeof(N2), alignof(N2)); O("N2", "M", BASEOFF(N2, M)); O("N2", "n", offsetof(N2, n));
  V("D", vt_D, 10);
  V("PVD", vt_PVD, 4);
  V("N2", vt_N2, 7);
  L("X1", sizeof(X1), alignof(X1)); O("X1", "x1", offsetof(X1, x1));
  V("X1", vt_X1, 10);
  L("Z", sizeof(Z), alignof(Z)); O("Z", "B3", BASEOFF(Z, B3));
  V("Z", vt_Z, 11);
  { VA a; VD d; VW w; VP2 p; VQ q;
    L("VA", sizeof(VA), alignof(VA)); O("VA", "VV", OBJOFF(VV, a)); printf("VB VA -3 %ld\n", VBOFF(a, -3));
    L("VD", sizeof(VD), alignof(VD)); O("VD", "VB2", OBJOFF(VB2, d)); O("VD", "VV", OBJOFF(VV, d));
    printf("VB VD -3 %ld\n", VBOFF(d, -3));
    L("VW", sizeof(VW), alignof(VW)); O("VW", "VE0", OBJOFF(VE0, w));
    L("VP2", sizeof(VP2), alignof(VP2)); O("VP2", "VNE", OBJOFF(VNE, p));
    L("VQ", sizeof(VQ), alignof(VQ)); O("VQ", "VV", OBJOFF(VV, q)); O("VQ", "VV2", OBJOFF(VV2, q));
    printf("VB VQ -3 %ld\n", VBOFF(q, -3)); printf("VB VQ -4 %ld\n", VBOFF(q, -4)); }
}
