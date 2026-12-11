/* SPDX-License-Identifier: Zlib */
/* A bit-field store is a read-modify-write of its storage unit. pxx read the
   unit BEFORE evaluating the right-hand side, so when the right-hand side was
   a call that wrote a neighbouring field (or a sibling bit-field in the same
   unit), the store wrote the stale unit back and lost that write. cc1plus'
   cp_lexer does `token->type = c_lex_with_flags (..., &token->flags, ...)`.
   Exit code 42 when every value matches gcc. */
struct tok { unsigned type : 8; unsigned keyword : 8; unsigned char flags; unsigned loc; };
static int lex (unsigned char *fl) { *fl = 193; return 5; }
static int lex2 (struct tok *t) { t->keyword = 9; return 6; }
static int n;
static int bump (struct tok *t) { t->loc = 77; return ++n; }

int main (void)
{
  struct tok t = { 0 };
  t.type = lex (&t.flags);
  if (t.type != 5 || t.flags != 193) return 1;
  t.type = lex2 (&t);
  if (t.type != 6 || t.keyword != 9) return 2;
  t.keyword = (t.type = 3) + 1;          /* an assignment on the right */
  if (t.type != 3 || t.keyword != 4) return 3;
  t.type = bump (&t) + 40;
  if (t.type != 41 || t.loc != 77 || t.flags != 193) return 4;
  return 42;
}
