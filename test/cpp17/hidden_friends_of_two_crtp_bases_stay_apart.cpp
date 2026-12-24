// friend operator== (const D &, const D &) in one CRTP base and (const
// RefType &, const RefType &) in another are two functions. They compared
// as one type and the second replaced the first, so a StringMap iterator's
// `it == m.end ()` found no operator== in every llvm unit that also
// included BinaryStreamArray.h (AsmParser.cpp, the PDB and CodeView units).
#include <cstdio>
template <typename D, typename V> struct Facade {
  bool operator!=(const D &R) const { return !(*static_cast<const D *>(this) == R); }
};
template <typename D, typename V> class Base : public Facade<D, V> {
protected:
  int *Ptr = nullptr;
public:
  Base() = default;
  explicit Base(int *p) : Ptr(p) {}
  friend bool operator==(const D &L, const D &R) { return L.Ptr == R.Ptr; }
};
template <class RefType, class ST> class RefBase {
protected:
  ST *B = nullptr;
public:
  friend bool operator==(const RefType &L, const RefType &R) { return L.B == R.B; }
};
struct BS { int q; };
class BRef : public RefBase<BRef, BS> { friend RefBase<BRef, BS>; };
template <typename V> struct Entry { V v; };
template <typename V> class CIt : public Base<CIt<V>, const Entry<V>> {
  using base = Base<CIt<V>, const Entry<V>>;
public:
  CIt() = default;
  explicit CIt(int *p) : base(p) {}
};
template <typename V> struct Map {
  int b[4];
  CIt<V> find(int k) const { return CIt<V>(const_cast<int *>(&b[k])); }
  CIt<V> end() const { return CIt<V>(const_cast<int *>(&b[3])); }
};
struct FCE { int x; };
struct G {
  Map<FCE> M;
  int f(int k) const { auto FC = M.find(k); if (FC == M.end()) return 1; return FC != M.end() ? 2 : 3; }
};
int main() { BRef r1, r2; std::printf("%d ", (int)(r1 == r2)); G g; std::printf("%d %d\n", g.f(3), g.f(1)); }
