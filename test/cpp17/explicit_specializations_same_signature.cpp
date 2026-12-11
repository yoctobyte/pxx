// equal to g++: two explicit specializations of one function template with the same
// signature (T only in the template arguments) are told apart by their arguments. gcc
// value-range.h's is_a <irange> (vrange &) ran is_a <frange>'s body, and cc1 hit an ICE
// in get_legacy_range on hello.c. A use from a template declared before them, too.
#include <cstdio>
#include <cstdlib>
struct vrange { int disc; };
struct irange : vrange { int lo; };
struct frange : vrange { double d; };

template <typename T>
inline bool
is_a (vrange &)
{
  std::abort ();
  return false;
}

template <typename T>
inline bool
is_a (const vrange &v)
{
  const T &derived = static_cast<const T &> (v);
  return is_a <T> (const_cast<T &> (derived));
}

template <typename T>
inline T &
as_a (vrange &v)
{
  if (!is_a <T> (v)) std::abort ();
  return static_cast <T &> (v);
}

template <>
inline bool
is_a <irange> (vrange &v)
{
  return v.disc == 1;
}

template <>
inline bool
is_a <frange> (vrange &v)
{
  return v.disc == 2;
}

static int legacy (const vrange &v)
{
  return is_a <irange> (v) ? 10 : is_a <frange> (v) ? 20 : 30;
}

int main ()
{
  irange i; i.disc = 1; i.lo = 4;
  frange f; f.disc = 2;
  irange &ri = as_a <irange> (i);
  vrange &vi = i, &vf = f;
  std::printf ("%d %d %d %d %d\n", legacy (i), legacy (f), ri.lo, (int) is_a <irange> (vf), (int) is_a <frange> (vf));
  (void) vi;
  return 0;
}
