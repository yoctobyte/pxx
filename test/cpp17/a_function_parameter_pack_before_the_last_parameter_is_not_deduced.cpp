// A function parameter pack that is not the last parameter is a
// non-deduced context ([temp.deduct.type]/5): its pack is what is given
// explicitly, or empty. fmt's ostream_params (T... params, int new_oflag)
// took (int) by giving the int to the pack, and the trailing int had no
// argument: "no viable function" (fmt's os-test).
#include <cstdio>
struct bs { int value; };
struct P {
  int oflag = 1;
  int size = 2;
  constexpr P () {}
  template <typename... T> P (T... params, int f) : P (params...) { oflag = f; }
  template <typename... T> P (T... params, bs b) : P (params...) { size = b.value; }
};
template <typename... T> P mk (T... t) { return P (t...); }
template <typename... T> int cnt (T..., int last) { return sizeof... (T) * 100 + last; }
int main () {
  P a (7); P b (bs {9}); P c = mk (); P d = mk (5); P e = mk (bs {4});
  std::printf ("%d %d %d %d %d %d %d %d %d %d %d\n", a.oflag, a.size, b.oflag, b.size, c.oflag, c.size, d.oflag, e.size, cnt (3), cnt<int> (1, 2), cnt<int, char> (1, 'a', 6));
}
