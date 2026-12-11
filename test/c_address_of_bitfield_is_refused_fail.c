/* SPDX-License-Identifier: Zlib */
/* C11 6.5.3.2p1: the operand of unary & may not be a bit-field. pxx took the
   address of the field's storage unit without a word; a C++ reference bound
   to gcc's TYPE_PRECISION bit-field (lowered to &t->...precision) read the
   whole word, and a pxx-built cc1 gave every integer type VOIDmode. pxx must
   refuse this file, as gcc does. */
struct T { unsigned a : 4; unsigned p : 10; unsigned q; };
int main (void)
{
  struct T t = { 1, 2, 3 };
  unsigned *u = &t.p;
  return (int) *u;
}
