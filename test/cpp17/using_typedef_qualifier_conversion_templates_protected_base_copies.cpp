// ninja's googletest (gtest-all.cc), four gaps:
//  - a using-declaration of a typedef as a qualifier (`using ::std::ostream;
//    ostream::fmtflags f`, gtest-printers.cc);
//  - copy-initialization through a conversion function template
//    (`template <typename L> operator M<L> ()`, ComparisonBase);
//  - a base's protected copy/move members serve the derived class's
//    implicit ones (MatcherBase), so `*this = Eq (s)` finds them;
//  - a function template-id as an argument to a deduced parameter
//    (`ForEach (list, Delete<TestInfo>)`) and under `&`.
#include <stdio.h>
#include <ostream>
#include <iostream>
#include <string>
#include <memory>
#include <vector>
namespace s { struct IB { typedef int fl; }; template <class C> struct BI : IB { };
  template <class C> struct BO : BI<C> { }; typedef BO<char> O; }
namespace t { using ::std::ostream; using ::s::O;
  int f (ostream *os) { ostream::fmtflags fl = os->flags (); O::fl x = 2; os->flags (fl); return x; } }

template <typename T> struct MI { virtual ~MI () {} virtual int get () const = 0; };
template <typename T> class MB {
 public:
  int get () const { return p ? p->get () : -1; }
 protected:
  MB () {}
  explicit MB (const MI<const T &> *q) : p (q) {}
  MB (const MB &) = default; MB &operator= (const MB &) = default;
  MB (MB &&) = default; MB &operator= (MB &&) = default;
  virtual ~MB () {}
 private:
  std::shared_ptr<const MI<const T &>> p;
};
template <typename T> class M : public MB<T> { public: M () {} explicit M (const MI<const T &> *q) : MB<T> (q) {} };
template <> class M<const std::string &> : public MB<const std::string &> {
 public:
  M () {}
  explicit M (const MI<const std::string &> *q) : MB<const std::string &> (q) {}
  M (const std::string &s);
  M (const char *s);
};
template <typename D, typename R> class CB {
 public:
  explicit CB (const R &r) : r_ (r) {}
  template <typename L> operator M<L> () const { return M<L> (new Impl<const L &> (r_)); }
 private:
  template <typename L, typename = R> class Impl : public MI<L> {
   public: explicit Impl (const R &r) : r_ (r) {} int get () const override { return (int) r_.size (); } R r_; };
  R r_;
};
template <typename R> class EqM : public CB<EqM<R>, R> { public: explicit EqM (const R &r) : CB<EqM<R>, R> (r) {} };
template <typename T> EqM<T> Eq (T x) { return EqM<T> (x); }
M<const std::string &>::M (const std::string &s) { *this = Eq (s); }
M<const std::string &>::M (const char *s) { *this = Eq (std::string (s)); }

template <class T> struct V { int v; V (int x) : v (x) {} };
struct C { template <typename L> operator V<L> () const { return V<L> ((int) sizeof (L)); } };

namespace in {
int sum = 0;
template <class Cn, class F> void ForEach (const Cn &c, F f) { for (auto x : c) f (x); }
template <typename T> static void Delete (T *x) { sum += *x; delete x; }
template <typename T> void Show (T *x) { sum += 10 * *x; }
}

int main () {
  printf ("%d", t::f (&std::cout));
  M<const std::string &> a ("hello"); M<const std::string &> b (std::string ("ab"));
  C c; V<double> v = c; V<char> w (c);
  printf (" %d %d %d %d", a.get (), b.get (), v.v, w.v);
  std::vector<int *> l; l.push_back (new int (3)); l.push_back (new int (4));
  in::ForEach (l, &in::Show<int>); in::ForEach (l, in::Delete<int>);
  printf (" %d\n", in::sum);
}
