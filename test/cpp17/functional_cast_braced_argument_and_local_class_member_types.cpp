// T ({}) is T made from one value-initialised argument, not T{} (fmt's
// parse_context<Char> ({})); and a class local to a function template
// keeps the instance's own type in its members' signatures (fmt's
// bounded_output_iterator in write_padded: `auto operator++ (int) ->
// bounded_output_iterator &` kept the pattern's class, "no constructor
// takes" its own type)
extern "C" int printf (const char *, ...);
template <typename Char> struct bsv {
  const Char *d; unsigned long n;
  constexpr bsv () noexcept : d (nullptr), n (0) {}
  constexpr bsv (const Char *s, unsigned long c) noexcept : d (s), n (c) {}
};
template <typename Char = char> class pc {
  bsv<Char> f; int next;
public:
  constexpr explicit pc (bsv<Char> fmt, int next_arg_id = 0) : f (fmt), next (next_arg_id) {}
  int k () const { return (int) f.n + next; }
};
template <typename Char> int go () { auto p = pc<Char> ({}); return p.k (); }
struct B0 { int n; B0 () : n (7) {} };
struct P { B0 f; P (B0 b) : f (b) {} };

template <typename It> It esc (It out, const char *s) { while (*s) *out++ = *s++; return out; }
template <typename O> int f (O it, unsigned long size, bool dbg) {
  struct B {
    O u; unsigned long bound;
    auto operator* () -> B & { return *this; }
    auto operator++ () -> B & { return *this; }
    auto operator++ (int) -> B & { return *this; }
    auto operator= (char c) -> B & { if (bound > 0) { *u++ = c; --bound; } return *this; }
    void set (B &o) { o.bound = bound + 1; }
    B copy () const { return *this; }
  };
  B x {it, 4}, y {it, 0};
  x.set (y);
  auto l = [=] (O i) { return dbg ? esc (B {i, size}, "hello").u : i; };
  return (int) (l (it) - it) * 10 + (int) y.copy ().bound;
}
int main () {
  char buf[16] = {0};
  auto q = pc<char> ({});
  printf ("%d %d %d\n", q.k (), go<char> (), P ({}).f.n);
  printf ("%d %d %s\n", f (buf, 3, true), f (buf, 3, false), buf);
  return 0;
}
