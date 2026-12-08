// The g++ oracle for abi_vtt.pas: vtables, VTTs and construction vtables
// of classes with virtual bases. Built with -fno-rtti -rdynamic; run as
//   nm -S abi_vtt_gxx | abi_vtt_gxx
// It reads its own symbol table to find every _ZTV/_ZTT/_ZTC symbol (the
// construction vtables are local, out of dladdr's reach) and prints each
// entry: a number, a function (D2 printed as D1: without virtual bases
// they are one function under two names), or for a VTT `symbol+bytes`.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <dlfcn.h>
#include <string>
#include <vector>
#include <algorithm>

struct VV { virtual void f(); virtual void k(); int v; };
struct VA : virtual VV { int a; void f() override; virtual void ga(); };
struct VB2 : virtual VV { char b; void k() override; };
struct VD : VA, VB2 { int d; void f() override; };
struct NE { virtual void g(); };
struct VP2 : virtual NE { int p; void g() override; };
struct X : virtual NE { int x; virtual void xf(); };
struct Y : X { int y; void g() override; };
struct Z : virtual X, virtual NE { int z; virtual void zf(); };
struct NE2 { virtual void h(); };
struct W : virtual NE, virtual NE2 { int w; void h() override; };
struct U : virtual W, virtual NE2 { virtual void uf(); };
struct B3 { virtual ~B3(); int z; };
struct DD : virtual B3 { ~DD(); };
struct P { virtual void p(); int pp; };
struct Q2 { virtual void q(); int qq; };
struct M : P, Q2 { int m; };
struct N : virtual M { void q() override; void p() override; };
void VV::f() {} void VV::k() {} void VA::f() {} void VA::ga() {} void VB2::k() {} void VD::f() {}
void NE::g() {} void VP2::g() {} void X::xf() {} void Y::g() {} void Z::zf() {}
void NE2::h() {} void W::h() {} void U::uf() {} B3::~B3() {} DD::~DD() {}
void P::p() {} void Q2::q() {} void N::q() {} void N::p() {}
// covariant returns
struct R1 { virtual ~R1(); int r1; };
struct R2 { virtual void z(); int r2; };
struct RD : R1, R2 { int rd; };
struct RV : virtual R2 { int rv; };
struct CA { virtual R2 *get(); virtual R2 *vget(); };
struct CB : CA { RD *get() override; RV *vget() override; };
struct C0 { virtual void c0(); long x; };
struct CC : C0, CA { RD *get() override; };
struct CE : CB { RD *get() override; };
R1::~R1() {} void R2::z() {} R2 *CA::get() { return 0; } R2 *CA::vget() { return 0; }
RD *CB::get() { return 0; } RV *CB::vget() { return 0; } void C0::c0() {} RD *CC::get() { return 0; }
RD *CE::get() { return 0; }
VD vd; VP2 vp2; Y y; Z z; U u; DD dd; N n;
RD rd; RV rv; CB cb; CC cc; CE ce;

struct Sym { unsigned long addr, size; std::string name; };

int main() {
  std::vector<Sym> syms; unsigned long mainAddr = 0;
  char line[4096];
  while (fgets(line, sizeof line, stdin)) {
    char a[64], sz[64], t[8], nm[3000];
    if (sscanf(line, "%63s %63s %7s %2999s", a, sz, t, nm) == 4) {
      std::string s = nm;
      if (s == "main") mainAddr = strtoul(a, 0, 16);
      if (s.compare(0, 4, "_ZTV") == 0 || s.compare(0, 4, "_ZTT") == 0 || s.compare(0, 4, "_ZTC") == 0)
        syms.push_back({strtoul(a, 0, 16), strtoul(sz, 0, 16), s});
    }
  }
  long base = (long)(char *)&main - (long)mainAddr;
  std::sort(syms.begin(), syms.end(), [](const Sym &x, const Sym &y) { return x.name < y.name; });
  for (auto &s : syms) {
    if (s.name == "_ZTVN10__cxxabiv117__class_type_infoE") continue;
    void **p = (void **)(base + s.addr);
    for (unsigned long i = 0; i < s.size / 8; i++) {
      void *e = p[i];
      Dl_info di;
      if (s.name.compare(0, 4, "_ZTT") == 0) {
        std::string at = "?";
        for (auto &o : syms)
          if ((unsigned long)e >= base + o.addr && (unsigned long)e < base + o.addr + o.size)
            at = o.name + "+" + std::to_string((unsigned long)e - (base + o.addr));
        printf("%s %lu %s\n", s.name.c_str(), i, at.c_str());
      } else if (e && dladdr(e, &di) && di.dli_sname && di.dli_saddr == e) {
        std::string nm = di.dli_sname;
        size_t k = nm.rfind("D2Ev");
        if (k != std::string::npos && k + 4 == nm.size()) nm.replace(k, 4, "D1Ev");
        printf("%s %lu %s\n", s.name.c_str(), i, nm.c_str());
      } else
        printf("%s %lu %ld\n", s.name.c_str(), i, (long)e);
    }
  }
}
