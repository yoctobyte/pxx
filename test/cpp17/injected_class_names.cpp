// A base class's injected class name, reached through a dependent
// typename-specifier: typename basic_ostream<C, T>::ios_base in libstdc++'s
// __ostream_insert. The base declares a constructor of the same name, which
// a typename-specifier ignores.
extern "C" int printf(const char*, ...);

namespace s {
struct ios_base {
  enum F { L = 32, R = 128, A = 176 };
  static const F adj = A;
  F fl;
  ios_base() : fl(R) {}
  F flags() const { return fl; }
};
template<class C, class T> struct basic_ios : public ios_base { };
template<class C, class T> struct basic_ostream : virtual public basic_ios<C, T> { };

template<class C, class T> int side(basic_ostream<C, T>& o) {
  typedef basic_ostream<C, T> OT;
  typedef typename OT::ios_base B;
  return ((o.flags() & B::adj) == B::L) ? 1 : 2;
}
template<class C, class T> int width(basic_ios<C, T>&) {
  typedef typename basic_ios<C, T>::ios_base B;
  return B::A - B::R;
}
}

struct Plain { int v; Plain() : v(5) {} };
struct Derived : Plain { };
template<class D> int plain(D& d) { typedef typename D::Plain P; P p; return p.v + d.v; }

int main() {
  s::basic_ostream<char, int> o;
  int a = s::side(o);
  o.fl = s::ios_base::L;
  int b = s::side(o);
  Derived d;
  printf("%d %d %d %d\n", a, b, s::width(o), plain(d));
  return 0;
}
