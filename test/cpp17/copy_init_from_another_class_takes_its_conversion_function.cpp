// [dcl.init]/17.6.3, [over.match.copy], [over.best.ics]/4: `T x = e` with
// e of another class considers T's converting constructors (their argument
// may not need a user-defined conversion of its own) and e's conversion
// functions. pxx made it T (e) always, so a constructor reached through a
// second user conversion won: nlohmann json's `binary_t b = j` took
// binary_t (const std::vector<uint8_t> &) through json's conversion to a
// vector, the array path ("type must be array, but is binary").
#include <cstdio>
#include <vector>

struct Bytes : std::vector<unsigned char> {
  int sub = -1;
  Bytes () = default;
  Bytes (const std::vector<unsigned char> &v) : std::vector<unsigned char> (v), sub (0) {}
};

template <typename T> struct tag {};
struct J {
  int kind;
  std::vector<unsigned char> get (tag<std::vector<unsigned char>>) const { return {9, 9}; }
  Bytes get (tag<Bytes>) const { Bytes b; b.push_back (1); b.push_back (2); b.push_back (3); b.sub = 42; return b; }
  int get (tag<int>) const { return kind; }
  template <typename T> operator T () const { return get (tag<T> {}); }
};

struct Celsius { double v; };
struct Temp { double k; operator Celsius () const { return {k - 273.0}; } };

struct Wrap {
  int n;
  Wrap (int x) : n (x * 10) {}
};
struct Num { operator int () const { return 4; } };

int main () {
  J j {7};
  Bytes b = j;
  std::vector<unsigned char> v = j;
  int i = j;
  Celsius c = Temp {300.0};
  Wrap w = 5;
  std::printf ("%zu %d %d | %zu %d | %d | %.1f | %d\n", b.size (), (int) b[2], b.sub, v.size (), (int) v[0], i, c.v, w.n);
  return 0;
}
