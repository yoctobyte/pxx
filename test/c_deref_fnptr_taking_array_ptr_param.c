/* SPDX-License-Identifier: Zlib */
/* `(*fp) (&ap)` where fp takes a `va_list *` -- gcc's diagnostic.cc calls
   `(*m_internal_error) (this, gmsgid, &ap)`. va_list is an array type, and a
   pointer-to-array PARAMETER leaked its row length out of the parameter list
   into the declarator: a local fn pointer read as a pointer to an array with
   no call signature, and a field's `*` decayed as an array row. The call was
   refused (before that refusal existed, silently dropped). Exit code 42 when
   every call ran. */
#include <stdarg.h>
struct ctx { int (*cb) (struct ctx *, va_list *); int base; };
static int take (struct ctx *c, va_list *ap) { return c->base + va_arg (*ap, int); }
static int row0 (char (*r)[2]) { return (*r)[1]; }

static int run (struct ctx *this_, ...)
{
  va_list ap;
  int r;
  va_start (ap, this_);
  r = ((*(this_)->cb)) (this_, &ap);       /* field, explicit deref */
  r += this_->cb (this_, &ap);             /* field, plain */
  va_end (ap);
  return r;
}

static int local (int n, ...)
{
  va_list ap;
  int (*fp) (struct ctx *, va_list *) = take;
  struct ctx c = { take, 0 };
  int r;
  va_start (ap, n);
  r = (*fp) (&c, &ap) + (0, fp) (&c, &ap);  /* local, deref and comma */
  va_end (ap);
  return r;
}

int main (void)
{
  struct ctx c = { take, 1 };
  char two[2] = { 0, 5 };
  int (*g) (char (*)[2]) = row0;
  int a = run (&c, 3, 4);        /* 1+3 + 1+4 = 9 */
  int b = local (2, 10, 13);     /* 23 */
  int d = (*g) (&two);           /* 5 */
  return a + b + d == 37 ? 42 : 1;
}
