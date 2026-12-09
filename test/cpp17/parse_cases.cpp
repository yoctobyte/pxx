// Reduced from libstdc++ 15 headers: each namespace is one construct the
// C++17 parser once got wrong (see the commit that added this file).

namespace c01 {  // t1
template<typename C> struct ct { typedef C char_type; static char_type* move(char_type* a, const char_type* b, int n); };
template<typename C>
  typename ct<C>::char_type*
  ct<C>::
  move(char_type* a, const char_type* b, int n) { return a; }
}

namespace c02 {  // t2
template<typename T, typename U> constexpr bool pc = true;
template<typename T, typename U> bool f(T a, U b) { if constexpr (pc<T, U>) return a < b; return false; }
}

namespace c03 {  // a1
template<typename F, typename T> struct TB { typedef int size_type; TB(F s, size_type n); };
template<typename F, typename T>
  TB<F, T>::
  TB(F s, size_type n) { }
}

namespace c04 {  // a2
template<typename C, typename T> struct it { typedef long difference_type; };
struct base : public it<int, bool> { };
struct B2 : public base { void f(long i) { difference_type n = i; } };
}

namespace c05 {  // a4
template<int I, typename... E> struct TI { template<typename... U> TI(const TI<I, U...>& in) : x(TI<I, U...>::tail(in)) { } int x; };
}

namespace c06 {  // a5
namespace std { class ep; template<typename E> ep mk(E) noexcept; }
namespace std { class ep { template<typename E> friend ep std::mk(E) noexcept; }; }
}

namespace c07 {  // a6
template<typename A> struct inv { constexpr operator bool() const { return true; } };
template<typename T> int g() { if constexpr (inv<T&>{}) return 1; return 0; }
}

namespace c08 {  // a7
template<unsigned B, char D> struct Dg { static constexpr bool valid = true; };
template<unsigned B, char D> struct NH { using dg = Dg<B, D>; using vd = typename dg::valid; };
}

namespace c09 {  // b8
template<int I, typename... E> struct TI { static int tail(int); template<typename... U> TI(int in) : x(TI<I, U...>::tail(in)) { } int x; };
}

namespace c10 {  // r1
template<typename T> struct MF;
template<typename R, typename C, typename... A> struct MF<R (C::*)(A...) const &> { };
}

namespace c11 {  // r1e
template<typename T> struct MF {};
struct C;
MF<int (C::*)> v;
}

namespace c12 {  // r3
struct bv { typedef int ci; friend ci operator+(const ci& x, long n) { ci t = x; return t; } };
}

namespace c13 {  // r4
template<typename I> struct uid { typedef I rt; template<typename G> rt op(G& g); };
template<typename I> template<typename G> typename uid<I>::rt uid<I>::op(G& g) { typedef typename G::result_type gr; return 0; }
}

namespace c14 {  // r5
template<bool B, int I> int ap(int);
template<int... V> void all() { (ap<true, V>(V + 1), ...); }
}

namespace c15 {  // r6
template<bool B, typename X, typename Y> struct cond { typedef X type; };
template<bool B, typename X, typename Y> using cond_t = typename cond<B,X,Y>::type;
template<typename... E> class tup { template<typename... U> static constexpr bool asg() { return true; }
 public: tup& operator=(cond_t<asg<const E&...>(), const tup&, int> x) { return *this; } };
}

namespace c16 {  // r10
template<typename... T> struct va { template<long I, typename... A> int emplace(A&&... a); template<typename U, typename... A> int emplace(A&&... a) { return this->emplace<3>(a...); } };
}

namespace c17 {  // s1
template<typename T, typename A> struct vec {};
template<typename T> struct hsh;
template<typename A> struct hsh<vec<bool, A>> { unsigned long operator()(const vec<bool, A>& b) const noexcept; };
template<typename A> unsigned long hsh<vec<bool, A>>::operator()(const vec<bool, A>& b) const noexcept { return 0; }
}

namespace c18 {  // s4
template<typename T, typename A> struct vec {};
template<typename T> struct hsh;
template<typename A> struct hsh<vec<bool, A> > { int f(); };
template<typename A> int hsh<vec<bool, A> >::f() { return 0; }
}

namespace c19 {  // l3
class loc { public: class id; class _Impl; loc(); };
class loc::_Impl { friend class loc; static const loc::id* const ids[]; };
}

namespace c20 {  // i2
namespace std {
enum _Ios_Iostate { _S_goodbit = 0 };
class ios_base { public: typedef _Ios_Iostate iostate; };
template<typename C, typename T = int> class basic_ios;
}
namespace std {
template<typename _CharT, typename _Traits> class basic_ios : public ios_base { public: void clear(iostate __state = _S_goodbit); };
}
namespace std {
template<typename _CharT, typename _Traits> void basic_ios<_CharT, _Traits>::clear(iostate __state) { }
}
}

namespace c21 {  // m4
void *ms(void *, int, unsigned long);
void *ms(void *, int, unsigned long) noexcept(true);
}

namespace c22 {  // f4
template<typename K> class mm;
template<typename K> class mp { template<typename K1> friend class mm; int x; };
template<typename K> class mm { template<typename K1> friend class mp; int y; };
int z;
}

namespace c23 {  // T::x < y compares (random.tcc)
template<typename T> struct nl { static const int digits = 3; };
template<typename T> bool f(T x) { return nl<T>::digits < 53 || (bool(x + 1u) && x < 2); }
}

namespace c24 {  // a value argument nested in a type argument is dependent (ratio)
template<long N, long D> struct ratio { };
template<typename A, typename B> struct less1 { typedef int type; };
template<typename A, typename B> struct less2 : less1<ratio<-A::num, A::den>, ratio<-B::num, B::den> >::type { };
}

namespace c25 {  // friend class X<T>; names, does not specialize (random.h)
template<typename I> class pd { public: struct pt { friend class pd<I>; void init(); }; };
template<typename I> void pd<I>::pt::init() { }
}

namespace c26 {  // deduction guides
template<typename A, typename B> struct pr { pr(A a, B b); };
template<typename A, typename B> pr(A, B) -> pr<A, B>;
template<typename T> struct op { template<typename U> op(const op<U>&) { } };
}

namespace c27 {  // T(f(a.b())) is an expression statement, T(g) a declaration
struct it { int b() { return 0; } };
int mk(int);
template<typename T> void f(it a) { T(mk(a.b())); }
}

namespace c28 {  // catch with an unnamed parameter; decltype(e)::member
struct bad { };
struct tg { typedef int bt; };
void f() { try { } catch (const bad&) { } }
template<typename T> void g(T t) { using u = typename decltype(t)::bt; }
}

namespace c29 {  // friend class through an inline namespace
inline namespace v1 { template<typename T> class lst; }
class nd { template<typename T> friend class c29::lst; };
template<typename T> bool operator==(const lst<T>&, const lst<T>&);
}

namespace c30 {  // gcc complex types and parts
__complex__ double z;
double re() { return __real__ z + __imag__ z; }
}

namespace c31 {  // template<class C> struct Outer::Inner<...> sees Outer's members
struct outer { template<typename P> struct ptr { }; template<typename S> struct task; };
template<typename R> struct outer::task<R(int)> { typedef ptr<R> ptr_type; ptr_type p; };
}

namespace c32 {  // a generic lambda: operator() is a member template, one invented parameter per auto
int use(int k) {
  auto f = [k](auto x, const auto &y, auto &&z, int w) { return x * k + y + z + w; };
  auto g = [](int a) { return a; };
  return g(k);
}
}
