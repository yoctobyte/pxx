// The g++ oracle for abi_bridge_layout.pas: class layout and vtables of the
// frontend's classes through cxx_abi_bridge.inc. Built with -rdynamic; run as
//   nm -S abi_bridge_layout_gxx | abi_bridge_layout_gxx
// It prints sizeof/alignof, member offsets (bit offsets for bit-fields),
// base offsets, every vtable entry (as abi_vtt_oracle.cpp does), and the
// vtable slot of each virtual function, read from its member pointer.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstddef>
#include <dlfcn.h>
#include <string>
#include <vector>
#include <algorithm>

struct S1 { char c; int i; short s; };
struct Bits { int a : 3; int b : 5; char c; int d : 20; unsigned e : 30; };
struct NP { int i; char c; NP(); }; NP::NP() {}
struct T2 : NP { char d; };
struct E {};
struct EB : E { int x; };
struct E2 { E e; int x; };
union Un { int i; double d; char c[3]; };
struct HasU { char c; Un u; };
struct Poly { virtual void f(); virtual void g(); int x; };
struct PD : Poly { void g(); virtual void h(); char c; };
struct Two { virtual void t(); int y; };
struct MI : Poly, Two { void t() override; int z; };
struct VB : virtual Poly { int v; };
struct Dt { virtual ~Dt(); int d; };
struct DtD : Dt { int e; };
struct Abs { virtual void p() = 0; int a; };
struct AbsD : Abs { void p() override; };
struct CovB2 { virtual Two *get(); };
struct CovD2 : CovB2 { MI *get() override; };
struct Ref { int &r; char c; };
enum class ES : short { a };
struct HasES { char c; ES e; };
void Poly::f() {} void Poly::g() {} void PD::g() {} void PD::h() {} void Two::t() {} void MI::t() {}
Dt::~Dt() {} void AbsD::p() {} Two *CovB2::get() { return 0; } MI *CovD2::get() { return 0; }
VB vb; DtD dtd; AbsD absd; CovD2 covd2; PD pd; MI mi;

#define SZ(T) printf("size %s %zu\nalign %s %zu\n", #T, sizeof(T), #T, alignof(T));
#define FO(T, m) { static char buf[sizeof(T)]; T *p = (T *)buf; printf("field %s.%s %ld\n", #T, #m, (long)((char *)&p->m - buf)); }
#define BO(T, B) { static char buf[sizeof(T)]; T *p = (T *)buf; printf("base %s.%s %ld\n", #T, #B, (long)((char *)static_cast<B *>(p) - buf)); }
#define BIT(T, m) { T x; memset(&x, 0, sizeof x); x.m = -1; unsigned char *q = (unsigned char *)&x; int k = 0; \
  while (!(q[k / 8] & (1 << (k % 8)))) k++; printf("field %s.%s %d\n", #T, #m, k); }
template <class P> long slot(P p) { long v; memcpy(&v, &p, sizeof v); return (v - 1) / 8; }
#define SL(T, f) printf("slot %s::%s %ld\n", #T, #f, slot(&T::f));

struct Sym { unsigned long addr, size; std::string name; };

int main() {
  SZ(S1) FO(S1, c) FO(S1, i) FO(S1, s)
  SZ(Bits) BIT(Bits, a) BIT(Bits, b) FO(Bits, c) BIT(Bits, d) BIT(Bits, e)
  SZ(NP) SZ(T2) FO(T2, d) BO(T2, NP)
  SZ(E) SZ(EB) FO(EB, x) BO(EB, E) SZ(E2) FO(E2, x)
  SZ(Un) SZ(HasU) FO(HasU, u)
  SZ(Poly) FO(Poly, x) SZ(PD) FO(PD, c) BO(PD, Poly)
  SZ(Two) SZ(MI) FO(MI, z) BO(MI, Poly) BO(MI, Two)
  { VB *p = &vb; printf("size VB %zu\nalign VB %zu\nfield VB.v %ld\nbase VB.Poly %ld\n", sizeof(VB), alignof(VB),
      (long)((char *)&p->v - (char *)p), (long)((char *)static_cast<Poly *>(p) - (char *)p)); }
  SZ(Dt) SZ(DtD) FO(DtD, e) SZ(Abs) SZ(Ref) FO(Ref, c) SZ(HasES) FO(HasES, e)
  SL(Poly, f) SL(Poly, g) SL(PD, g) SL(PD, h) SL(Two, t) SL(MI, t) SL(AbsD, p) SL(CovB2, get) SL(CovD2, get)
  std::vector<Sym> syms; unsigned long mainAddr = 0;
  char line[4096];
  while (fgets(line, sizeof line, stdin)) {
    char a[64], sz[64], t[8], nm[3000];
    if (sscanf(line, "%63s %63s %7s %2999s", a, sz, t, nm) == 4) {
      std::string s = nm;
      if (s == "main") mainAddr = strtoul(a, 0, 16);
      if (s.compare(0, 4, "_ZTV") == 0 && s.compare(0, 18, "_ZTVN10__cxxabiv11") != 0)
        syms.push_back({strtoul(a, 0, 16), strtoul(sz, 0, 16), s});
    }
  }
  long base = (long)(char *)&main - (long)mainAddr;
  std::sort(syms.begin(), syms.end(), [](const Sym &x, const Sym &y) { return x.name < y.name; });
  for (auto &s : syms) {
    void **p = (void **)(base + s.addr);
    for (unsigned long i = 0; i < s.size / 8; i++) {
      void *e = p[i];
      Dl_info di;
      if (e && dladdr(e, &di) && di.dli_sname && di.dli_saddr == e) {
        std::string nm = di.dli_sname;
        size_t k = nm.rfind("D2Ev");
        if (k != std::string::npos && k + 4 == nm.size()) nm.replace(k, 4, "D1Ev");
        printf("%s %lu %s\n", s.name.c_str(), i, nm.c_str());
      } else
        printf("%s %lu %ld\n", s.name.c_str(), i, (long)e);
    }
  }
}
