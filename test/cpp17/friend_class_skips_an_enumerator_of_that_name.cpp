// `friend class Array;` inside a class with an enumerator named Array: an
// elaborated type specifier skips non-type names ([basic.lookup.elab]), so
// the friend is the namespace's class Array. pxx took the enumerator as
// "nothing found" and declared a new class Array, which hid the real one
// from every later out-of-line `Array::insert` (llvm json::Value's
// `enum Kind { ..., Array, Object }` with `friend class Array;`, JSON.h:566,
// 8 LLVMSupport units).
#include <cstdio>
#include <vector>
namespace json {
class Array;
class Object;
class Value;
class Array {
  std::vector<Value> V;
public:
  using iterator = std::vector<Value>::iterator;
  using const_iterator = std::vector<Value>::const_iterator;
  iterator begin();
  const_iterator cbegin() const;
  iterator insert(const_iterator P, const Value &E);
  size_t size() const;
};
class Object { int n = 3; public: int count() const; };
class Value {
public:
  enum Kind { Null, Boolean, Array, Object };
  Value(int x) : x(x) {}
  Kind kind() const { return x > 10 ? Object : x > 0 ? Array : Null; }
  int get() const { return x; }
private:
  int x;
  friend class Array;
  friend class Object;
};
inline Array::iterator Array::begin() { return V.begin(); }
inline Array::const_iterator Array::cbegin() const { return V.cbegin(); }
inline typename Array::iterator Array::insert(const_iterator P, const Value &E) { return V.insert(P, E); }
inline size_t Array::size() const { return V.size(); }
inline int Object::count() const { return n; }
}
int main() {
  json::Array a;
  a.insert(a.cbegin(), json::Value(4));
  a.insert(a.cbegin(), json::Value(20));
  json::Object o;
  std::printf("%d %d %d %d %d\n", (int)a.size(), a.begin()->get(), (int)a.begin()->kind(),
              (int)json::Value(0).kind(), o.count());
  return 0;
}
