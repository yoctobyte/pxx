// SPDX-License-Identifier: Zlib
// `new (p) T ()` value-initializes: a class whose default constructor is not
// user-provided is zeroed first, then its implicit constructor runs. pxx
// left the old bytes: gcc's vec::safe_grow_cleared builds elements with
// `::new (dst) T ()` (vec's `vec () = default;`), and genmatch's vector of
// vectors kept a junk pointer in a slot it had never pushed to (SIGSEGV).
// Compared with g++.
#include <new>
#include <cstdio>
#include <cstring>

struct plain { int a; long b; };
template <typename T> struct vecish { T *m_vec; vecish () = default; };
struct counted { int n; counted () : n (7) {} };
struct mixed { int x; counted c; long y; };

template <typename T> void construct (T *dst, unsigned n)
{
  for (; n; ++dst, --n)
    ::new (static_cast<void *> (dst)) T ();
}

int main ()
{
  alignas (16) unsigned char buf[128];
  std::memset (buf, 0xab, sizeof buf);
  construct ((vecish<int> *) buf, 3);
  vecish<int> *v = (vecish<int> *) buf;
  std::printf ("%d %d %d\n", v[0].m_vec == nullptr, v[1].m_vec == nullptr, v[2].m_vec == nullptr);

  std::memset (buf, 0xab, sizeof buf);
  plain *p = ::new (static_cast<void *> (buf)) plain ();
  std::printf ("%d %ld\n", p->a, p->b);

  std::memset (buf, 0xab, sizeof buf);
  mixed *m = ::new (static_cast<void *> (buf)) mixed ();
  std::printf ("%d %d %ld\n", m->x, m->c.n, m->y);

  std::memset (buf, 0xab, sizeof buf);
  vecish<long> *w = new (buf + 64) vecish<long> ();
  plain *q = new (buf) plain {};
  std::printf ("%d %d %ld\n", w->m_vec == nullptr, q->a, q->b);
  return 0;
}
