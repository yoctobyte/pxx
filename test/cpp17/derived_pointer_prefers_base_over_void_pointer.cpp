// a derived-class pointer converts to a pointer to its base better than to
// void* ([over.ics.rank]/4.4), cv-qualified void* included: os << ss.rdbuf()
// picks operator<<(streambuf*), not operator<<(const void*) (cmake's
// os << mainFileBuffer.rdbuf())
#include <cstdio>
#include <sstream>
struct SB { virtual ~SB() {} };
struct SSB : SB { };
struct SSSB : SSB { };
struct OS {
  int operator<<(SB* p) { return 1; }
  int operator<<(const void* p) { return 2; }
  int operator<<(bool b) { return 3; }
};
int f(SB*) { return 1; }
int f(const volatile void*) { return 2; }
int g(SSB*) { return 1; }
int g(SB*) { return 2; }
int g(void*) { return 3; }
template<class C> struct TSB { virtual ~TSB() {} };
template<class C> struct TSSB : TSB<C> { };
template<class C> struct TOS {
  int operator<<(TSB<C>* p) { return 1; }
  int operator<<(const void* p) { return 2; }
};
int main() {
  OS o; SSB b; SSSB c; int i = 0; TOS<char> t; TSSB<char> tb;
  std::printf("%d %d %d %d\n", o << &b, o << &c, o << &i, o << (SB*)nullptr);
  std::printf("%d %d %d %d\n", f(&b), f(&i), g(&c), g((void*)&b));
  std::printf("%d\n", t << &tb);
  std::ostringstream a, s; a << "x"; s << a.rdbuf();
  std::istringstream in("copied"); std::ostringstream out; out << in.rdbuf();
  std::printf("[%s] %d\n", out.str().c_str(), (int)s.fail());
  return 0;
}
