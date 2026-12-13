// `D (...) : B (...)` where D's base is a specialization B<...>: inside D the
// bare template name B is that base's injected class name (llvm's
// `template <> class parser<bool> : public basic_parser<bool>` with
// `parser (Option &O) : basic_parser (O) {}`, and
// `BinaryStreamRef::BinaryStreamRef (...) : BinaryStreamRefBase (Stream)`);
// it was "a mem-initializer names a non-class"
#include <cstdio>
struct Option { int v; };
template <class T> class basic_parser { public: Option &O; basic_parser(Option &o) : O(o) {} };
template <class T> class parser;
extern template class basic_parser<bool>;
template <> class parser<bool> : public basic_parser<bool> { public: parser(Option &O) : basic_parser(O) {} };
template <class Ref, class S> class RefBase { public: S *St; int k; RefBase(S &s, int k = 1) : St(&s), k(k) {} };
struct Stream { int n = 5; };
class Ref : public RefBase<Ref, Stream> { public: Ref(Stream &s); Ref(Stream &s, int k); Ref(); };
Ref::Ref(Stream &s) : RefBase(s) {}
Ref::Ref(Stream &s, int k) : RefBase{s, k} {}
static Stream gs;
Ref::Ref() : Ref(gs, 9) {}
template class basic_parser<bool>;
int main() {
  Option o{3}; parser<bool> p(o); Stream s; Ref r(s), r2(s, 4), r3;
  std::printf("%d %d %d %d %d\n", p.O.v, r.St->n, r.k, r2.k, r3.k);
  return 0;
}
