// A reference to a class bound from an unrelated class through its
// conversion function calls that function and binds the result. pxx
// converted to the referenced class by value instead, slicing a copy into
// an abstract base: gcc's gimple_infer_range::range() (return m_ranges[i],
// value_range to const vrange &) returned a vrange whose vtable held only
// __cxa_pure_virtual, and pxx-built cc1 aborted in evrp at -O2 on
// while (n-- > 0) s += *p++;
#include <cstdio>
#include <new>

struct vrange
{
  unsigned char m_kind, m_disc;
  virtual ~vrange () { }
  virtual int type () const = 0;
};
struct irange : vrange
{
  long lo, hi;
  irange () { m_disc = 1; lo = hi = 0; }
  irange (const irange &o) : vrange (o) { m_disc = 1; lo = o.lo; hi = o.hi; }
  int type () const override { return 10 + (int) lo; }
};
struct prange : vrange
{
  long v;
  prange () { m_disc = 2; v = 0; }
  prange (const prange &o) : vrange (o) { m_disc = 2; v = o.v; }
  ~prange () { }
  int type () const override { return 20 + (int) v; }
};

class value_range
{
public:
  value_range () : m_buffer () { m_vrange = 0; }
  value_range (const vrange &r) { init (r); }
  ~value_range () { if (m_vrange) m_vrange->~vrange (); }
  vrange &operator= (const vrange &r)
  {
    if (m_vrange) m_vrange->~vrange ();
    init (r);
    return *m_vrange;
  }
  value_range &operator= (const value_range &r) { *this = *r.m_vrange; return *this; }
  operator const vrange & () const { return *m_vrange; }
private:
  void init (const vrange &r)
  {
    if (r.m_disc == 1) m_vrange = new (&m_buffer.ints) irange (static_cast<const irange &> (r));
    else m_vrange = new (&m_buffer.pointers) prange (static_cast<const prange &> (r));
  }
  vrange *m_vrange;
  union buffer_type
  {
    irange ints;
    prange pointers;
    buffer_type () { }
    ~buffer_type () { }
  } m_buffer;
};

class infer
{
public:
  infer (int k)
  {
    num = 0;
    if (k > 0) add_nonzero (k);
    if (k > 1) { irange i; i.lo = k; add (i); }
  }
  void add_nonzero (int k) { prange nz; nz.v = k; add (nz); }
  void add (vrange &r) { m_ranges[num] = r; if (num < 3) num++; }
  const vrange &range (unsigned i) const { return m_ranges[i]; }
  unsigned num;
  value_range m_ranges[4];
};

static int use (const vrange &r) { return r.type (); }

int main ()
{
  infer f (3);
  int s = 0;
  for (unsigned x = 0; x < f.num; x++)
    s = s * 100 + use (f.range (x));
  const vrange &c = f.m_ranges[0];
  std::printf ("%u %d %d\n", f.num, s, c.type ());
  return 0;
}
