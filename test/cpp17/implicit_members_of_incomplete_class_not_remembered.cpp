// a class's implicit members asked about while it is only declared are
// not remembered: std::pair<K, V> instantiated with V incomplete (llvm's
// json::Object, `using value_type = Storage::value_type` naming
// DenseMapPair<ObjectKey, Value>) asked about V's assignment, and the
// implicit move assignment made then later competed with V's own
// (`Out = nullptr` was ambiguous, JSON.cpp:424)
extern "C" int printf (const char *, ...);
#include <cstddef>
#include <utility>
struct V;
template <typename K, typename T> struct MP : public std::pair<K, T> { using std::pair<K, T>::pair; };
template <typename K, typename T> struct M { using value_type = MP<K, T>; value_type *b = nullptr; };
struct O { using S = M<int, V>; S m; using value_type = S::value_type; };
struct V {
  int k;
  V (std::nullptr_t) : k (4) {}
  V (const char *) : k (3) {}
  V (const V &o) : k (o.k) {}
  V (V &&o) : k (o.k) {}
  V &operator= (const V &o) { k = o.k; return *this; }
  V &operator= (V &&o) { k = o.k + 10; return *this; }
};
int main () { V v ("x"); v = nullptr; O o; O::value_type p (1, v); p.second = nullptr; printf ("%d %d %d\n", v.k, p.first, p.second.k); }
