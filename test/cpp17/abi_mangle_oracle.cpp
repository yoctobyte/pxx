// The g++ oracle for abi_mangle.pas: every definition here has a twin
// case in the harness. `make` diffs the sorted symbol lists.
#include <string>
#include <vector>
#include <ostream>
#include <cstddef>
void f() {}
int f(int, char *, const char &) { return 0; }
namespace a { namespace b { struct X {}; void g(X, X *) {} int gv; } }
struct A {
  A(); ~A();
  void m() const; static int s; int operator+(int); operator int();
  virtual void v(); void rq() &&;
};
A::A() {} A::~A() {} void A::m() const {} int A::s; int A::operator+(int) { return 0; }
A::operator int() { return 0; } void A::v() {} void A::rq() && {}
template <class T> T tf(T a, T *) { return a; }
template int tf<int>(int, int *);
void s1(const std::string &) {}
std::vector<int> v1(std::vector<int> &x) { return x; }
void s2(std::ostream &) {}
void fp(void (*)(int)) {}
void mp(int A::*) {}
void mfp(void (A::*)() const) {}
void arr(int (&)[4]) {}
void rr(std::string &&) {}
template <class T> struct W { void put(const T &); };
template <class T> void W<T>::put(const T &) {}
template struct W<int>;
void va(int, ...) {}
template <int N> struct I {};
void li(I<5>, I<-3>) {}
void bt(bool, long long, unsigned long, double, long double, wchar_t, char16_t,
        char32_t, signed char, unsigned char, short, __int128, float, std::nullptr_t) {}
std::string f1() { return {}; }
std::vector<std::string> fv() { return {}; }
template <class... T> void vt(T...) {}
template void vt<int, char>(int, char);
void al(std::allocator<int>) {}
void same(std::string, std::string) {}
void ws(a::b::X, a::b::X, const a::b::X *, W<a::b::X> &) {}
// local entities, operators new/delete, member templates, anonymous namespace
int *lc() { static int x; return &x; }
int *lc2() { { static int y; (void)y; } static int y; return &y; }
int *lc3(int) { struct Foo { int m() { return 1; } }; static std::string s; return (int *)(Foo().m() + &s); }
void *operator new(std::size_t n) { return (void *)n; }
void operator delete(void *) noexcept {}
void operator delete[](void *, std::size_t) noexcept {}
struct C { template <class U> void mt(U); };
template <class U> void C::mt(U) {}
template void C::mt<long>(long);
namespace { void anon() {} }
void (*keep_anon)() = anon;
struct B1 { virtual void h(); int b1; };
struct B2 { virtual void h2(); int b2; };
struct D : B1, B2 { void h2() override; };
void B1::h() {} void B2::h2() {} void D::h2() {}
