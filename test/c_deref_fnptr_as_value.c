/* SPDX-License-Identifier: Zlib */
/* `*fp` used as a VALUE (not called) is the function designator, which
   decays straight back to the same pointer. pxx loaded through it instead,
   so `p = *add1;`, `p = *get (add1);` and `p = *p;` stored code bytes as a
   pointer and the next call crashed. libstdc++'s tuple<..., int (*) (...)>
   lowers to `_M_head_impl = (*forward ((*h)))` (libcody's server.cc). A
   POINTER to a function pointer still loads: `*pp`. Exit code 42 when all
   calls land where gcc's do. */
typedef int (*fn) (int);
struct h { fn fp; };
static int add1 (int x) { return x + 1; }
static int add2 (int x) { return x + 2; }
static fn get (fn f) { return f; }

int main (void)
{
  struct h s;
  fn p = add2, q;
  fn *pp = &p;
  int r = 0;
  s.fp = (*get (add1));       r += s.fp (1);    /* 2 */
  q = *get (add1);            r += q (2);       /* 3 */
  q = *add1;                  r += q (3);       /* 4 */
  q = **add1;                 r += q (4);       /* 5 */
  q = *p;                     r += q (5);       /* 7: add2 */
  q = *pp;                    r += q (6);       /* 8: a real load */
  q = **pp;                   r += q (7);       /* 9 */
  r += (*pp) (2);                               /* 4 */
  return r == 42 ? 42 : r;
}
